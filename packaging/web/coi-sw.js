// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

// Cross-origin isolation for static hosts that cannot send response headers
// (GitHub Pages). The multi-threaded WebAssembly build needs SharedArrayBuffer,
// which browsers only expose to pages served with COOP and COEP. This file is
// both the service worker that adds those headers and the script that
// registers it.
if (typeof window === 'undefined') {
    self.addEventListener('install', () => self.skipWaiting());
    self.addEventListener('activate', (event) => event.waitUntil(self.clients.claim()));
    self.addEventListener('fetch', (event) => {
        const request = event.request;
        if (request.cache === 'only-if-cached' && request.mode !== 'same-origin') {
            return;
        }
        event.respondWith(fetch(request).then((response) => {
            if (response.status === 0) {
                return response;
            }
            const headers = new Headers(response.headers);
            headers.set('Cross-Origin-Opener-Policy', 'same-origin');
            headers.set('Cross-Origin-Embedder-Policy', 'require-corp');
            return new Response(response.body, {
                status: response.status,
                statusText: response.statusText,
                headers,
            });
        }));
    });
} else if (!window.crossOriginIsolated && window.isSecureContext && 'serviceWorker' in navigator) {
    // The first visit must be reloaded so that the page itself is served by the
    // worker. The flag prevents a reload loop if isolation still fails.
    navigator.serviceWorker.register(document.currentScript.src)
        .then(() => navigator.serviceWorker.ready)
        .then(() => {
            if (!sessionStorage.getItem('coiReloaded')) {
                sessionStorage.setItem('coiReloaded', '1');
                window.location.reload();
            }
        });
} else if (window.crossOriginIsolated) {
    sessionStorage.removeItem('coiReloaded');
}
