// windows/SenseCAP_WeatherTests/Support/MockHttpMessageHandler.cs
//
// Purpose:
//   A stub HTTP handler that lets tests answer requests without the network.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Net.Http;
using System.Net;
using System.Text;

namespace SenseCAP_WeatherTests.Support;

/// <summary>
/// A stub <see cref="HttpMessageHandler"/> that intercepts every request
/// made through an <see cref="HttpClient"/> built on it, so the networking
/// classes' actual request-building/response-parsing code can be exercised
/// in tests without touching the real network. This is the Windows
/// equivalent of the iOS/macOS test suite's <c>MockURLProtocol</c> — same
/// role (a per-test request handler set on a fresh client), different
/// mechanism (.NET's own <c>HttpMessageHandler</c> extension point instead
/// of <c>URLProtocol</c>).
/// </summary>
public sealed class MockHttpMessageHandler : HttpMessageHandler
{
    /// <summary>Set by each test before making a request. Returns the response for the given request, or throws to simulate a transport-level failure.</summary>
    public Func<HttpRequestMessage, HttpResponseMessage>? Handler { get; set; }

    /// <inheritdoc/>
    /// <param name="request">The outgoing request.</param>
    /// <param name="cancellationToken">Checked before the handler runs.</param>
    /// <returns>A completed task with <see cref="Handler"/>'s response.</returns>
    /// <exception cref="OperationCanceledException">If the token is already cancelled.</exception>
    /// <exception cref="InvalidOperationException">If <see cref="Handler"/> was not set.</exception>
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken)
    {
        cancellationToken.ThrowIfCancellationRequested();
        if (Handler == null)
        {
            throw new InvalidOperationException("MockHttpMessageHandler.Handler was not set before the request was made.");
        }
        return Task.FromResult(Handler(request));
    }

    /// <summary>
    /// Builds an <see cref="HttpClient"/> backed by a fresh
    /// <see cref="MockHttpMessageHandler"/>, for a test to inject into the
    /// client under test and then drive via <see cref="Handler"/>.
    /// </summary>
    /// <returns>The client and its handler.</returns>
    public static (HttpClient Client, MockHttpMessageHandler Handler) CreateClient()
    {
        var handler = new MockHttpMessageHandler();
        return (new HttpClient(handler), handler);
    }

    /// <summary>Convenience for the common case: respond with a fixed status code and JSON string body.</summary>
    /// <param name="statusCode">The HTTP status code to respond with.</param>
    /// <param name="body">The response body text.</param>
    public void RespondWith(int statusCode, string body)
    {
        Handler = _ => new HttpResponseMessage((HttpStatusCode)statusCode)
        {
            Content = new StringContent(body, Encoding.UTF8, "application/json"),
        };
    }
}
