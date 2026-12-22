// coi-sw.js
// Bradley Christensen - 2022-2026
//
// Service worker that adds the cross-origin isolation headers to every response, for hosts that can't send them
// (GitHub Pages). The game's worker threads need SharedArrayBuffer, which browsers only allow on isolated pages.
// shell.html registers this and reloads once it's in control. ServeWeb.py sends the headers itself, so it's unused there.

self.addEventListener("install", function()
{
    self.skipWaiting();
});

self.addEventListener("activate", function(event)
{
    event.waitUntil(self.clients.claim());
});

function AddIsolationHeaders(response)
{
    // Opaque responses (status 0) can't be read or changed
    if (response.status === 0)
    {
        return response;
    }

    var headers = new Headers(response.headers);
    headers.set("Cross-Origin-Opener-Policy", "same-origin");
    headers.set("Cross-Origin-Embedder-Policy", "require-corp");
    return new Response(response.body, { status: response.status, statusText: response.statusText, headers: headers });
}

self.addEventListener("fetch", function(event)
{
    var request = event.request;

    // Chrome throws on these if they're fetched from a service worker
    if (request.cache === "only-if-cached" && request.mode !== "same-origin")
    {
        return;
    }

    // GitHub Pages lets browsers reuse files for 10 minutes without asking, so after a deploy the page could load a mix of old
    // and new ones. "no-cache" always asks the server first, but unchanged files still come from the cache.
    event.respondWith(fetch(request, { cache: "no-cache" }).then(AddIsolationHeaders));
});
