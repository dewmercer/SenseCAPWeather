// android/app/src/test/java/org/davemercer/sensecapweather/ui/RadarTest.kt
//
// Purpose:
//   Tests for the radar tile maths (RadarTiles) and the tile store's caching, retry and rate-limit
//   behaviour.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.ui

import okhttp3.OkHttpClient
import org.davemercer.sensecapweather.networking.MockServer
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** Ports of ios/SenseCAP_WeatherTests/Views/RadarTilesTests.swift and RadarTileStoreTests.swift. */
class RadarTilesTest {
    /** Zoom beyond the maximum uses part of a parent tile. */
    @Test fun sourceUpscalesPastMaxZoom() {
        val deep = RadarTiles.source("t", 9, 83, 182)
        assertEquals(RadarTileKey("t", 7, 20, 45), deep.key)
        assertEquals(2, deep.shift)
        assertEquals(3, deep.subX)
        assertEquals(2, deep.subY)
        val shallow = RadarTiles.source("t", 6, 10, 22)
        assertEquals(RadarTileKey("t", 6, 10, 22), shallow.key)
        assertEquals(0, shallow.shift)
    }

    /** Tiles covering a rectangle. */
    @Test fun tilesInRect() {
        val size = 1.0 / 64
        assertEquals(listOf(10 to 22), RadarTiles.tiles(10 * size, 22 * size, 11 * size, 23 * size, 6))
        assertEquals(4, RadarTiles.tiles(0.0, 0.0, 1.0, 1.0, 1).size)
    }

    /** The tile URL fills the template. */
    @Test fun keyURL() =
        assertEquals("https://h/p/256/7/20/45/2/1_1.png", RadarTileKey("https://h/p/256/{z}/{x}/{y}/2/1_1.png", 7, 20, 45).url)

    /** Retry-After parses, with a default for missing or bad values. */
    @Test fun retryAfterParsing() {
        assertEquals(120L, RadarTileStore.retryAfter("120"))
        assertEquals(RadarTileStore.RATE_LIMIT_PAUSE_SECONDS, RadarTileStore.retryAfter(null))
        assertEquals(RadarTileStore.RATE_LIMIT_PAUSE_SECONDS, RadarTileStore.retryAfter("0"))
        assertEquals(RadarTileStore.RATE_LIMIT_PAUSE_SECONDS, RadarTileStore.retryAfter("soon"))
    }
}

/** Tests for RadarTileStore against a mock server with a settable clock. */
class RadarTileStoreTest {
    /** The mock tile server. */
    private val mock = MockServer()
    /** The store's current time, moved by the tests. */
    private var time: Instant = Instant.ofEpochSecond(1_000_000)
    /** The store under test; tiles are kept as raw bytes. */
    private val store = RadarTileStore(OkHttpClient(), now = { time }, decode = { it })
    /** A tile from one frame. */
    private val tileA get() = RadarTileKey("${mock.base}/a/{z}/{x}/{y}.png", 6, 1, 2)
    /** The same tile from another frame. */
    private val tileB get() = RadarTileKey("${mock.base}/b/{z}/{x}/{y}.png", 6, 1, 2)

    /** Shuts the mock server down. */
    @After fun tearDown() = mock.close()

    /**
     * Makes the server answer every request with a status.
     * @param status HTTP status code.
     * @param retryAfter Retry-After header value, or null to omit it.
     */
    private fun serve(status: Int, retryAfter: String? = null) {
        mock.server.dispatcher = object : mockwebserver3.Dispatcher() {
            /**
             * Records the request and returns the configured status.
             * @param request the received request.
             * @return the response.
             */
            override fun dispatch(request: mockwebserver3.RecordedRequest): mockwebserver3.MockResponse {
                mock.requests.add(request)
                return mockwebserver3.MockResponse.Builder().code(status).body("png").apply {
                    retryAfter?.let { addHeader("Retry-After", it) }
                }.build()
            }
        }
    }

    /**
     * Fetches a tile and waits up to 5 s for completion.
     * @param key tile to fetch.
     * @throws AssertionError if the fetch doesn't finish in time.
     */
    private fun fetchAndWait(key: RadarTileKey) {
        val done = CountDownLatch(1)
        store.fetch(key) { done.countDown() }
        assertTrue("fetch ended", done.await(5, TimeUnit.SECONDS))
    }

    /**
     * Asserts the store skips fetching a tile.
     * @param key tile to fetch.
     * @throws AssertionError if a fetch completes or a request is made.
     */
    private fun assertNotFetched(key: RadarTileKey) {
        val before = mock.requests.size
        val done = CountDownLatch(1)
        store.fetch(key) { done.countDown() }
        assertFalse("fetch should not run", done.await(300, TimeUnit.MILLISECONDS))
        assertEquals(before, mock.requests.size)
    }

    /** A loaded tile is not fetched again. */
    @Test fun loadedTileIsCached() {
        serve(200)
        fetchAndWait(tileA)
        assertTrue(store.hasAll(listOf(tileA)))
        assertTrue(store.isComplete(listOf(tileA)))
        assertNotFetched(tileA)
    }

    /** A failed tile is retried only after the delay. */
    @Test fun failedTileWaitsBeforeRetry() {
        serve(500)
        fetchAndWait(tileA)
        assertEquals(1, mock.requests.size)
        assertNotFetched(tileA)
        time = time.plusSeconds(RadarTileStore.RETRY_DELAY_SECONDS - 1)
        assertNotFetched(tileA)
        time = time.plusSeconds(2)
        fetchAndWait(tileA)
        assertEquals(2, mock.requests.size)
    }

    /** A frame of failed tiles isn't complete. */
    @Test fun frameWithOnlyFailedTilesIsNotComplete() {
        serve(500)
        fetchAndWait(tileA)
        assertFalse(store.isComplete(listOf(tileA)))
        assertFalse(store.hasAll(listOf(tileA)))
        assertTrue(store.hasAll(emptyList()))
    }

    /** A 429 pauses all fetches for Retry-After. */
    @Test fun rateLimitPausesAllFetchesForRetryAfter() {
        serve(429, "120")
        fetchAndWait(tileA)
        assertNotFetched(tileB)
        time = time.plusSeconds(119)
        assertNotFetched(tileB)
        time = time.plusSeconds(2)
        fetchAndWait(tileB)
        assertEquals(2, mock.requests.size)
    }

    /** A 429 without Retry-After uses the default pause. */
    @Test fun rateLimitWithoutRetryAfterUsesDefaultPause() {
        serve(429)
        fetchAndWait(tileA)
        time = time.plusSeconds(RadarTileStore.RATE_LIMIT_PAUSE_SECONDS - 1)
        assertNotFetched(tileB)
        time = time.plusSeconds(2)
        fetchAndWait(tileB)
        assertEquals(2, mock.requests.size)
    }
}
