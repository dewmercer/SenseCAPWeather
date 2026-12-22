// android/app/src/test/java/org/davemercer/sensecapweather/networking/MockServer.kt
//
// Purpose:
//   A MockWebServer wrapper used by the HTTP client tests.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

package org.davemercer.sensecapweather.networking

import mockwebserver3.Dispatcher
import mockwebserver3.MockResponse
import mockwebserver3.MockWebServer
import mockwebserver3.RecordedRequest
import java.util.Collections

/**
 * A MockWebServer that answers every request through [handler] and records each one — the JVM
 * equivalent of the iOS tests' MockURLProtocol.
 */
class MockServer {
    /** The underlying mock server. */
    val server = MockWebServer().apply { start() }
    /** Every request received, in order. */
    val requests: MutableList<RecordedRequest> = Collections.synchronizedList(mutableListOf())

    /** Base URL of the server, without a trailing slash. */
    val base: String get() = server.url("/").toString().trimEnd('/')

    /**
     * Answers each request with (status, body).
     * @param handler maps a request to an HTTP status and body.
     */
    fun respond(handler: (RecordedRequest) -> Pair<Int, String>) {
        server.dispatcher = object : Dispatcher() {
            /**
             * Records the request and answers it with the handler.
             * @param request the received request.
             * @return the response.
             */
            override fun dispatch(request: RecordedRequest): MockResponse {
                requests.add(request)
                val (code, body) = handler(request)
                return MockResponse.Builder().code(code).body(body).build()
            }
        }
    }

    /** Shuts the server down. */
    fun close() = server.close()
}
