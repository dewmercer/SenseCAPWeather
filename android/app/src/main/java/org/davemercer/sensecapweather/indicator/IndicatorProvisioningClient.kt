// android/app/src/main/java/org/davemercer/sensecapweather/indicator/IndicatorProvisioningClient.kt
//
// Purpose:
//   BLE scanning and provisioning of a SenseCAP Indicator, plus the language tag sent to it, the failure
//   type and the discovered-device model.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.le.ScanResult
import android.content.Context
import android.os.Build
import com.espressif.provisioning.DeviceConnectionEvent
import com.espressif.provisioning.ESPConstants
import com.espressif.provisioning.ESPDevice
import com.espressif.provisioning.ESPProvisionManager
import com.espressif.provisioning.WiFiAccessPoint
import com.espressif.provisioning.listeners.BleScanListener
import com.espressif.provisioning.listeners.ProvisionListener
import com.espressif.provisioning.listeners.ResponseListener
import com.espressif.provisioning.listeners.WiFiScanListener
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withTimeoutOrNull
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.models.Credentials
import org.greenrobot.eventbus.EventBus
import org.greenrobot.eventbus.Subscribe
import org.greenrobot.eventbus.ThreadMode
import org.json.JSONObject
import java.util.Locale
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException

/** The language tag the Indicator is told to use (the firmware's i18n_lang_from_tag accepts these). */
object IndicatorLanguage {
    /** Languages the app is translated into, besides English and Portuguese. */
    private val SIMPLE = setOf("fr", "de", "es", "it", "nl")

    /**
     * Maps a locale to the tag the firmware understands.
     * @param locale the app's current locale.
     * @return "fr"/"de"/"es"/"it"/"nl", "pt-BR" for Brazil, "pt-PT" for other Portuguese, else "en".
     */
    fun tag(locale: Locale): String = when {
        locale.language in SIMPLE -> locale.language
        locale.language == "pt" -> if (locale.country == "BR") "pt-BR" else "pt-PT"
        else -> "en"
    }
}

/**
 * A pairing failure.
 * @param message user-facing (translated) description.
 */
/** A pairing failure with a user-facing message. */
class IndicatorProvisioningException(message: String) : Exception(message)

/**
 * One Indicator advertising over BLE.
 * @property name its advertised name, e.g. "PROV_1A2B3C".
 * @property device the Bluetooth device to connect to.
 * @property serviceUuid the first service UUID it advertises, needed to connect.
 */
data class DiscoveredIndicator(val name: String, val device: BluetoothDevice, val serviceUuid: String) {
    /** The name to show the user. */
    val displayName: String get() = PairableDeviceName.display(name)
}

/**
 * Pairs a SenseCAP Indicator over Espressif's BLE wifi_provisioning/protocomm protocol — the Android counterpart of
 * IndicatorProvisioningClient.swift, using Espressif's own Android library: Security 1 with proof-of-possession
 * "abcd1234", the SenseCAP credentials (and app language) sent to the "sensecap-creds" custom endpoint first, then
 * Wi-Fi.
 * @param context any context; used for permissions, strings and the library's manager.
 */
class IndicatorProvisioningClient(private val context: Context) {
    /** The Espressif library's provisioning manager. */
    private val manager = ESPProvisionManager.getInstance(context.applicationContext)
    /** Backing state of [discovered]. */
    private val _discovered = MutableStateFlow<List<DiscoveredIndicator>>(emptyList())
    /** Backing state of [scanning]. */
    private val _scanning = MutableStateFlow(false)

    /** Indicators found by the current/last scan. */
    val discovered: StateFlow<List<DiscoveredIndicator>> = _discovered

    /** Whether a scan is running. */
    val scanning: StateFlow<Boolean> = _scanning

    /** Permissions BLE scanning and connecting need on this Android version. */
    val requiredPermissions: Array<String>
        get() = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }

    /** Clears the device list and starts a BLE scan for devices named "PROV_…" (needs [requiredPermissions]). */
    /** Starts a BLE scan for devices named "PROV_…" (needs [requiredPermissions]). */
    @SuppressLint("MissingPermission")
    fun startScanning() {
        _discovered.value = emptyList()
        _scanning.value = true
        manager.searchBleEspDevices(DEVICE_PREFIX, object : BleScanListener {
            /** Scan could not start: marks scanning as over. */
            override fun scanStartFailed() { _scanning.value = false }
            /**
             * Adds a newly seen device to [discovered]; ignores one without an advertised name or service UUID.
             * @param device the Bluetooth device found.
             * @param scanResult its advertisement data.
             */
            override fun onPeripheralFound(device: BluetoothDevice, scanResult: ScanResult) {
                val name = scanResult.scanRecord?.deviceName ?: return
                val uuid = scanResult.scanRecord?.serviceUuids?.firstOrNull()?.toString() ?: return
                if (_discovered.value.none { it.name == name }) _discovered.value = _discovered.value + DiscoveredIndicator(name, device, uuid)
            }
            /** Scan finished: marks scanning as over. */
            override fun scanCompleted() { _scanning.value = false }
            /**
             * Scan failed: marks scanning as over.
             * @param e the cause (ignored).
             */
            override fun onFailure(e: Exception) { _scanning.value = false }
        })
    }

    /** Stops scanning. */
    @SuppressLint("MissingPermission")
    fun stopScanning() {
        runCatching { manager.stopBleScan() }
        _scanning.value = false
    }

    /** The device with an open connection, or null. Used only on the main thread. */
    private var connected: ESPDevice? = null

    /** The advertised name of [connected]. */
    private var connectedName = ""

    /** Forgets [connected] when its connection closes. */
    private val connectionWatcher = object {
        /**
         * The library's connection event.
         * @param event only a disconnection matters here.
         */
        @Subscribe(threadMode = ThreadMode.MAIN)
        fun onEvent(event: DeviceConnectionEvent) {
            if (event.eventType == ESPConstants.EVENT_DEVICE_DISCONNECTED) disconnect()
        }
    }

    /**
     * Asks a device which Wi-Fi networks it can see, connecting to it first if need be. It stays connected, for
     * [provision] or another search: call [disconnect] when finished with it.
     * @param indicator the scanned device to ask.
     * @return the networks' names, strongest first; empty if it found none or the search failed.
     * @throws IndicatorProvisioningException if the device can't be reached or doesn't answer in time.
     */
    suspend fun searchNetworks(indicator: DiscoveredIndicator): List<String> {
        var answered = false
        try {
            val device = ensureConnected(indicator)
            val found = withTimeoutOrNull(NETWORK_SEARCH_TIMEOUT_MS) { findAccessPoints(device) }
                ?: throw IndicatorProvisioningException(context.getString(R.string.indicator_no_response))
            answered = true
            return WiFiNetworkList.names(found)
        } finally {
            if (!answered) disconnect() // failed or cancelled, so another attempt starts afresh
        }
    }

    /** Closes the connection, if there is one. The device then waits to be paired again. */
    fun disconnect() {
        val device = connected ?: return
        connected = null
        EventBus.getDefault().unregister(connectionWatcher)
        runCatching { device.disconnectDevice() }
    }

    /**
     * Connects to a device, unless it already is connected.
     * @param indicator the scanned device.
     * @return the library's handle for it.
     * @throws IndicatorProvisioningException if it can't be reached.
     */
    private suspend fun ensureConnected(indicator: DiscoveredIndicator): ESPDevice {
        connected?.let { if (connectedName == indicator.name) return it }
        disconnect()
        val device = manager.createESPDevice(ESPConstants.TransportType.TRANSPORT_BLE, ESPConstants.SecurityType.SECURITY_1)
        device.proofOfPossession = PROOF_OF_POSSESSION
        try {
            connect(device, indicator)
        } catch (e: Exception) {
            runCatching { device.disconnectDevice() }
            throw e
        }
        connected = device
        connectedName = indicator.name
        EventBus.getDefault().register(connectionWatcher)
        return device
    }

    /**
     * Runs one search for Wi-Fi networks on a device.
     * @param device the connected device.
     * @return every access point it found; empty if there are none or the search failed.
     */
    private suspend fun findAccessPoints(device: ESPDevice): List<FoundAccessPoint> = suspendCancellableCoroutine { continuation ->
        device.scanNetworks(object : WiFiScanListener {
            /**
             * The search finished.
             * @param wifiList what it found.
             */
            override fun onWifiListReceived(wifiList: ArrayList<WiFiAccessPoint>) {
                if (continuation.isActive) continuation.resume(wifiList.map { FoundAccessPoint(it.wifiName.orEmpty(), it.rssi) })
            }

            /**
             * The search failed, or found nothing.
             * @param e the cause (ignored).
             */
            override fun onWiFiScanFailed(e: Exception) { if (continuation.isActive) continuation.resume(emptyList()) }
        })
    }

    /**
     * Connects unless [searchNetworks] already has, sends the SenseCAP credentials, then the Wi-Fi network, and always
     * disconnects afterwards.
     * @param credentials the SenseCAP credentials to hand over.
     * @param ssid Wi-Fi network name the Indicator should join.
     * @param passPhrase that network's password.
     * @param indicator the scanned device to pair.
     * @param preferences the settings message ([DevicePreferencesMessage]); sent only to a reTerminal E1002.
     * @throws IndicatorProvisioningException with a translated message when connecting, sending the credentials or
     *     joining Wi-Fi fails.
     */
    suspend fun provision(credentials: Credentials, ssid: String, passPhrase: String, indicator: DiscoveredIndicator, preferences: ByteArray) {
        try {
            val device = ensureConnected(indicator)
            if (PairableDeviceName.isReTerminal(indicator.name)) sendPreferences(device, preferences)
            sendCredentials(device, credentials)
            provisionWiFi(device, ssid, passPhrase)
        } finally {
            disconnect()
        }
    }

    /**
     * Connects and waits for the library's DeviceConnectionEvent.
     * @param device the library's handle for the Indicator.
     * @param indicator the scanned device and its service UUID.
     * @throws IndicatorProvisioningException if the event reports anything but a successful connection.
     */
    /** Waits for the library's DeviceConnectionEvent after connecting. */
    @SuppressLint("MissingPermission")
    private suspend fun connect(device: ESPDevice, indicator: DiscoveredIndicator) = suspendCancellableCoroutine { continuation ->
        val subscriber = object {
            /**
             * Resumes the waiting coroutine according to the connection event.
             * @param event the library's connection event.
             */
            @Subscribe(threadMode = ThreadMode.MAIN)
            fun onEvent(event: DeviceConnectionEvent) {
                EventBus.getDefault().unregister(this)
                if (!continuation.isActive) return
                when (event.eventType) {
                    ESPConstants.EVENT_DEVICE_CONNECTED -> continuation.resume(Unit)
                    ESPConstants.EVENT_DEVICE_DISCONNECTED -> continuation.resumeWithException(
                        IndicatorProvisioningException(context.getString(R.string.indicator_connect_failed, context.getString(R.string.indicator_disconnected))),
                    )
                    else -> continuation.resumeWithException(
                        IndicatorProvisioningException(context.getString(R.string.indicator_connect_failed, context.getString(R.string.indicator_could_not_connect))),
                    )
                }
            }
        }
        EventBus.getDefault().register(subscriber)
        continuation.invokeOnCancellation { runCatching { EventBus.getDefault().unregister(subscriber) } }
        device.connectBLEDevice(indicator.device, indicator.serviceUuid)
    }

    /**
     * Sends the display settings to a reTerminal E1002. They're a convenience, so a failure is ignored: pairing goes on
     * and the device uses its defaults.
     * @param device a connected reTerminal.
     * @param message from [DevicePreferencesMessage.encode].
     */
    private suspend fun sendPreferences(device: ESPDevice, message: ByteArray) = suspendCancellableCoroutine { continuation ->
        device.sendDataToCustomEndPoint(DevicePreferencesMessage.ENDPOINT, message, object : ResponseListener {
            /**
             * The device answered; whether it accepted the settings doesn't matter here.
             * @param returnData the reply (ignored).
             */
            override fun onSuccess(returnData: ByteArray?) { if (continuation.isActive) continuation.resume(Unit) }

            /**
             * The send itself failed.
             * @param e the cause (ignored).
             */
            override fun onFailure(e: Exception) { if (continuation.isActive) continuation.resume(Unit) }
        })
    }

    /**
     * Sends the credentials JSON to the custom endpoint; the firmware answers "SUCCESS".
     * @param device a connected device.
     * @param credentials the SenseCAP credentials to send.
     * @throws IndicatorProvisioningException if sending fails or the reply isn't "SUCCESS".
     */
    /** Sends the credentials JSON; the firmware answers "SUCCESS". */
    private suspend fun sendCredentials(device: ESPDevice, credentials: Credentials) = suspendCancellableCoroutine { continuation ->
        val payload = JSONObject()
            .put("device_eui", credentials.deviceEUI)
            .put("api_id", credentials.apiID)
            .put("api_key", credentials.apiKey)
            .put("language", IndicatorLanguage.tag(context.resources.configuration.locales[0]))
            .toString().toByteArray(Charsets.UTF_8)
        device.sendDataToCustomEndPoint(CUSTOM_ENDPOINT, payload, object : ResponseListener {
            /**
             * Checks the firmware's reply.
             * @param returnData the reply bytes, or null when there is none.
             */
            override fun onSuccess(returnData: ByteArray?) {
                val reply = returnData?.toString(Charsets.UTF_8)?.trim('\u0000').orEmpty()
                if (!continuation.isActive) return
                if (reply == "SUCCESS") continuation.resume(Unit)
                else continuation.resumeWithException(IndicatorProvisioningException(
                    context.getString(R.string.indicator_credentials_rejected, reply.ifEmpty { context.getString(R.string.indicator_no_response) }),
                ))
            }

            /**
             * The send itself failed.
             * @param e the cause.
             */
            override fun onFailure(e: Exception) {
                if (continuation.isActive) continuation.resumeWithException(IndicatorProvisioningException(
                    context.getString(R.string.indicator_credentials_rejected, e.localizedMessage.orEmpty()),
                ))
            }
        })
    }

    /**
     * Sends the Wi-Fi network and waits for the Indicator to join it.
     * @param device a connected device.
     * @param ssid network name.
     * @param passPhrase network password.
     * @throws IndicatorProvisioningException if any provisioning step fails.
     */
    /** Sends the Wi-Fi network and waits for the Indicator to join it. */
    private suspend fun provisionWiFi(device: ESPDevice, ssid: String, passPhrase: String) = suspendCancellableCoroutine { continuation ->
        /**
         * Fails the waiting coroutine, if still active.
         * @param message the underlying error text, or null.
         */
        fun fail(message: String?) {
            if (continuation.isActive) continuation.resumeWithException(IndicatorProvisioningException(
                context.getString(R.string.indicator_wifi_failed, message.orEmpty()),
            ))
        }
        device.provision(ssid, passPhrase, object : ProvisionListener {
            /**
             * The secure session could not be created.
             * @param e the cause.
             */
            override fun createSessionFailed(e: Exception) = fail(e.localizedMessage)
            /** Progress callback; nothing to do. */
            override fun wifiConfigSent() = Unit
            /**
             * Sending the Wi-Fi settings failed.
             * @param e the cause.
             */
            override fun wifiConfigFailed(e: Exception) = fail(e.localizedMessage)
            /** Progress callback; nothing to do. */
            override fun wifiConfigApplied() = Unit
            /**
             * Applying the Wi-Fi settings failed.
             * @param e the cause.
             */
            override fun wifiConfigApplyFailed(e: Exception) = fail(e.localizedMessage)
            /**
             * The Indicator reported that it could not join.
             * @param failureReason the device's reason.
             */
            override fun provisioningFailedFromDevice(failureReason: ESPConstants.ProvisionFailureReason) = fail(failureReason.name)
            /** The Indicator joined the network: resumes the coroutine. */
            override fun deviceProvisioningSuccess() { if (continuation.isActive) continuation.resume(Unit) }
            /**
             * Any other provisioning failure.
             * @param e the cause.
             */
            override fun onProvisioningFailed(e: Exception) = fail(e.localizedMessage)
        })
    }

    private companion object {
        /** Advertised-name prefix of an Indicator in pairing mode. */
        const val DEVICE_PREFIX = "PROV_"

        /** Proof of possession the firmware is built with (seeed_studio/shared/weather_core/net/provisioning.c). */
        const val PROOF_OF_POSSESSION = "abcd1234"

        /** The firmware's custom endpoint for SenseCAP credentials. */
        const val CUSTOM_ENDPOINT = "sensecap-creds"

        /** Longest wait for a device's list of Wi-Fi networks, ms. A search takes about 3 seconds. */
        const val NETWORK_SEARCH_TIMEOUT_MS = 20_000L
    }
}
