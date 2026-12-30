// android/app/src/main/java/org/davemercer/sensecapweather/indicator/AddIndicatorScreen.kt
//
// Purpose:
//   The Compose screens for adding a SenseCAP Indicator: scanning for devices and entering the Wi-Fi
//   network to pair with.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.indicator

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.SettingsInputAntenna
import androidx.compose.material.icons.filled.WbSunny
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ExposedDropdownMenu
import androidx.compose.material3.ExposedDropdownMenuAnchorType
import androidx.compose.material3.ExposedDropdownMenuBox
import androidx.compose.material3.ExposedDropdownMenuDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.ListItem
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import kotlinx.coroutines.launch
import org.davemercer.sensecapweather.R
import org.davemercer.sensecapweather.SenseCAPApplication
import org.davemercer.sensecapweather.ui.Caption
import org.davemercer.sensecapweather.ui.SubPage
import kotlin.coroutines.cancellation.CancellationException

/**
 * Settings → Add SenseCAP Indicator (AddIndicatorView.swift): scan for Indicators in pairing mode, pick one, enter the
 * Wi-Fi network it should join, and pair.
 * @param onBack leaves the screen; also called once pairing succeeds.
 */
@Composable
fun AddIndicatorScreen(onBack: () -> Unit) {
    val context = LocalContext.current
    val client = remember { IndicatorProvisioningClient(context) }
    val discovered by client.discovered.collectAsStateWithLifecycle()
    val scanning by client.scanning.collectAsStateWithLifecycle()
    var selected by remember { mutableStateOf<DiscoveredIndicator?>(null) }
    var granted by remember {
        mutableStateOf(client.requiredPermissions.all { ContextCompat.checkSelfPermission(context, it) == android.content.pm.PackageManager.PERMISSION_GRANTED })
    }
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { result ->
        granted = result.values.all { it }
        if (granted) client.startScanning()
    }
    LaunchedEffect(Unit) { if (granted) client.startScanning() else launcher.launch(client.requiredPermissions) }
    DisposableEffect(Unit) { onDispose { client.stopScanning() } }

    val indicator = selected
    if (indicator != null) {
        WiFiStep(client, indicator, onBack = { selected = null }, onComplete = onBack)
        return
    }
    SubPage(stringResource(R.string.add_sensecap_indicator_or_epaper_display), onBack) { modifier ->
        Column(modifier) {
            when {
                !granted -> Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    Text(stringResource(R.string.indicator_permission_needed))
                    Button({ launcher.launch(client.requiredPermissions) }) { Text(stringResource(R.string.allow)) }
                }
                discovered.isEmpty() -> Column(
                    Modifier.fillMaxWidth().padding(32.dp), horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    Icon(Icons.Filled.SettingsInputAntenna, null, Modifier.size(44.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
                    Text(stringResource(if (scanning) R.string.looking_for_devices else R.string.no_devices_found), style = MaterialTheme.typography.titleMedium)
                    Caption(stringResource(R.string.indicator_make_sure))
                    if (scanning) CircularProgressIndicator() else OutlinedButton({ client.startScanning() }) { Text(stringResource(R.string.rescan)) }
                }
                else -> LazyColumn {
                    items(discovered, key = { it.name }) { found ->
                        ListItem(
                            headlineContent = { Text(found.displayName) },
                            leadingContent = { Icon(Icons.Filled.WbSunny, null) },
                            modifier = Modifier.clickable { client.stopScanning(); selected = found },
                        )
                    }
                    item {
                        TextButton({ client.startScanning() }, Modifier.padding(8.dp), enabled = !scanning) { Text(stringResource(R.string.rescan)) }
                    }
                }
            }
        }
    }
}

/**
 * The Wi-Fi step for one Indicator.
 * @param client the provisioning client that found the Indicator.
 * @param indicator the Indicator to pair.
 * @param onBack returns to the device list.
 * @param onComplete called after pairing succeeds.
 */
@Composable
private fun WiFiStep(client: IndicatorProvisioningClient, indicator: DiscoveredIndicator, onBack: () -> Unit, onComplete: () -> Unit) {
    val app = LocalContext.current.applicationContext as SenseCAPApplication
    var networks by remember { mutableStateOf(emptyList<String>()) } // strongest first
    var choice by remember { mutableStateOf<WiFiNetworkChoice>(WiFiNetworkChoice.Undecided) }
    var typedName by remember { mutableStateOf("") } // used when choice is Other
    var searches by remember { mutableIntStateOf(0) } // raised by Rescan
    var searching by remember { mutableStateOf(true) }
    var password by remember { mutableStateOf("") }
    var pairing by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf<String?>(null) }
    val scope = rememberCoroutineScope()
    val ssid = choice.ssid(typedName)
    LaunchedEffect(searches) {
        searching = true
        networks = try {
            client.searchNetworks(indicator)
        } catch (_: IndicatorProvisioningException) {
            emptyList() // a name can still be typed
        }
        choice = choice.afterSearch(networks)
        searching = false
    }
    DisposableEffect(client) { onDispose { client.disconnect() } }
    SubPage(indicator.displayName, onBack) { modifier ->
        Column(modifier.verticalScroll(rememberScrollState()).padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            NetworkMenu(networks, choice, enabled = !searching && !pairing) { choice = it }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                OutlinedButton({ searches++ }, enabled = !searching && !pairing) {
                    Text(stringResource(if (searching) R.string.looking_for_networks else R.string.rescan))
                }
                if (searching) CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp)
            }
            Caption(stringResource(if (!searching && networks.isEmpty()) R.string.networks_not_found else R.string.networks_found_by_device))
            if (choice == WiFiNetworkChoice.Other) {
                OutlinedTextField(typedName, { typedName = it }, Modifier.fillMaxWidth(), enabled = !pairing, singleLine = true,
                    label = { Text(stringResource(R.string.wifi_network_name)) }, keyboardOptions = KeyboardOptions(autoCorrectEnabled = false))
            }
            OutlinedTextField(password, { password = it }, Modifier.fillMaxWidth(), enabled = !pairing, singleLine = true,
                label = { Text(stringResource(R.string.wifi_password)) }, visualTransformation = PasswordVisualTransformation())
            Caption(stringResource(R.string.indicator_will_join, indicator.displayName))
            Button(
                onClick = {
                    val credentials = app.credentials.credentials.value ?: return@Button
                    pairing = true
                    scope.launch {
                        try {
                            val settings = app.settings
                            val preferences = DevicePreferencesMessage.encode(
                                settings.units.value, settings.tileOrder.value, settings.hiddenTiles.value,
                                settings.forecastModel.value, settings.windArrowConvention.value,
                            )
                            client.provision(credentials, ssid, password, indicator, preferences)
                            onComplete()
                        } catch (e: CancellationException) {
                            throw e
                        } catch (e: Exception) {
                            error = e.localizedMessage
                        } finally {
                            pairing = false
                        }
                    }
                },
                enabled = ssid.isNotEmpty() && !pairing && !searching, // the connection can't carry a search as well
                modifier = Modifier.fillMaxWidth(),
            ) {
                if (pairing) CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp) else Text(stringResource(R.string.pair))
            }
        }
    }
    error?.let {
        AlertDialog(
            onDismissRequest = { error = null },
            title = { Text(stringResource(R.string.couldnt_pair)) },
            text = { Text(it) },
            confirmButton = { TextButton({ error = null }) { Text(stringResource(android.R.string.ok)) } },
        )
    }
}

/**
 * The menu of Wi-Fi networks, ending with one for typing another name.
 * @param networks the names to offer.
 * @param choice what's chosen now.
 * @param enabled whether it can be opened.
 * @param onChoose called with the new choice.
 */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun NetworkMenu(networks: List<String>, choice: WiFiNetworkChoice, enabled: Boolean, onChoose: (WiFiNetworkChoice) -> Unit) {
    var open by remember { mutableStateOf(false) }
    val text = when (choice) {
        WiFiNetworkChoice.Undecided -> stringResource(R.string.choose_a_network)
        is WiFiNetworkChoice.Listed -> choice.name
        WiFiNetworkChoice.Other -> stringResource(R.string.other_network)
    }
    ExposedDropdownMenuBox(open && enabled, { open = it }) {
        OutlinedTextField(
            text, {}, Modifier.menuAnchor(ExposedDropdownMenuAnchorType.PrimaryNotEditable, enabled).fillMaxWidth(),
            enabled = enabled, readOnly = true, singleLine = true, label = { Text(stringResource(R.string.wifi_network)) },
            trailingIcon = { ExposedDropdownMenuDefaults.TrailingIcon(open && enabled) },
        )
        ExposedDropdownMenu(open && enabled, { open = false }) {
            networks.forEach { name ->
                DropdownMenuItem({ Text(name) }, { open = false; onChoose(WiFiNetworkChoice.Listed(name)) })
            }
            if (networks.isNotEmpty()) HorizontalDivider()
            DropdownMenuItem({ Text(stringResource(R.string.other_network)) }, { open = false; onChoose(WiFiNetworkChoice.Other) })
        }
    }
}
