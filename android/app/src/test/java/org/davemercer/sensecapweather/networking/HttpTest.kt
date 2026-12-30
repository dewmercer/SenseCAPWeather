// android/app/src/test/java/org/davemercer/sensecapweather/networking/HttpTest.kt
//
// Purpose:
//   Tests for where response bodies are read, and for connections lost while reading one.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.test.runTest
import mockwebserver3.MockResponse
import mockwebserver3.MockWebServer
import mockwebserver3.SocketEffect
import okhttp3.OkHttpClient
import okhttp3.ResponseBody.Companion.asResponseBody
import okio.Buffer
import okio.ForwardingSource
import okio.buffer
import org.davemercer.sensecapweather.models.Credentials
import org.davemercer.sensecapweather.models.HistoryRange
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test
import java.util.Collections

/** Android refuses network reads on the main thread, so no body may be read on the caller's. */
class HttpTest {
    /** The mock server for each test. */
    private val server = MockWebServer().apply { start() }

    /** Threads that have read a response body. */
    private val readers: MutableSet<Thread> = Collections.synchronizedSet(mutableSetOf())

    /** A client that notes in [readers] which thread reads each body. */
    private val http = OkHttpClient.Builder().addInterceptor { chain ->
        val response = chain.proceed(chain.request())
        val body = response.body
        val noted = object : ForwardingSource(body.source()) {
            /**
             * Notes the thread, then reads.
             * @param sink receives the bytes.
             * @param byteCount most bytes to read.
             * @return bytes read, or -1 at the end.
             */
            override fun read(sink: Buffer, byteCount: Long): Long {
                readers.add(Thread.currentThread())
                return super.read(sink, byteCount)
            }
        }
        response.newBuilder().body(noted.buffer().asResponseBody(body.contentType(), body.contentLength())).build()
    }.build()

    /** A SenseCAP client that reads through [http]. */
    private val senseCAP = SenseCAPClient(Credentials("EUI", "id", "key"), http, server.url("/openapi").toString())

    /** Shuts the server down. */
    @After fun tearDown() = server.close()

    /** Checks that a body was read, and not on this thread. */
    private fun assertReadElsewhere() {
        assertTrue(readers.isNotEmpty())
        assertTrue(Thread.currentThread() !in readers)
    }

    /** @return a response whose connection closes part-way through its body. */
    private fun cutShort() = MockResponse.Builder().body("x".repeat(100_000)).onResponseBody(SocketEffect.CloseSocket()).build()

    /** fetchText reads off the caller's thread. */
    @Test fun fetchTextReadsOffTheCallersThread(): Unit = runBlocking {
        server.enqueue(MockResponse.Builder().body("hello").build())
        fetchText(http, server.url("/").toString())
        assertReadElsewhere()
    }

    /** SenseCAPClient reads off the caller's thread. */
    @Test fun senseCAPReadsOffTheCallersThread(): Unit = runBlocking {
        server.enqueue(MockResponse.Builder().body("""{"code": "0", "data": {}}""").build())
        assertTrue(senseCAP.fetchHistory("4097", HistoryRange.DAY).isEmpty())
        assertReadElsewhere()
    }

    /** A connection lost during the body is a network failure to fetchText's callers. */
    @Test fun fetchTextReportsALostConnection() = runTest {
        server.enqueue(cutShort())
        try {
            fetchText(http, server.url("/").toString())
            fail("expected ServiceException.Network")
        } catch (_: ServiceException.Network) {
        }
    }

    /** A connection lost during the body is a network failure to SenseCAPClient's callers. */
    @Test fun senseCAPReportsALostConnection() = runTest {
        server.enqueue(cutShort())
        try {
            senseCAP.fetchHistory("4097", HistoryRange.DAY)
            fail("expected SenseCAPException.Network")
        } catch (_: SenseCAPException.Network) {
        }
    }
}
