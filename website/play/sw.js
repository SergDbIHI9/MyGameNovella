const CACHE_NAME = 'shards-of-the-past-pwa-v0942';

const PRECACHE_URLS = [
  './',
  './index.html',
  './player.css',
  './player.js',
  './manifest.webmanifest',
  './icons/icon-192.png',
  './icons/icon-512.png',
  '../downloads/ShardsOfThePast.novel',
  '../assets/bg_home.png',
  '../assets/bg_school.png',
  '../assets/bg_forest.png',
  '../assets/cg_panic_forest.png',
  '../assets/bg_archive.png',
  '../assets/char_ren.png',
  '../assets/char_yuna.png',
  '../assets/char_hiro.png',
  '../assets/char_mika.png',
  '../assets/char_keeper.png',
  '../assets/char_mio.png',
  './audio/bgm_mystery.wav',
  './audio/sfx_heartbeat.wav',
  './audio/sfx_glass.wav'
];

self.addEventListener('install', (event) => {
  event.waitUntil(
    caches.open(CACHE_NAME)
      .then((cache) => Promise.all(
        PRECACHE_URLS.map((url) => cache.add(url).catch(() => null))
      ))
      .then(() => self.skipWaiting())
  );
});

self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys()
      .then((keys) => Promise.all(
        keys.filter((key) => key !== CACHE_NAME).map((key) => caches.delete(key))
      ))
      .then(() => self.clients.claim())
  );
});

self.addEventListener('fetch', (event) => {
  if (event.request.method !== 'GET') return;
  event.respondWith(
    caches.match(event.request, { ignoreSearch: true }).then((cached) => {
      if (cached) return cached;
      return fetch(event.request).then((response) => {
        if (response && response.status === 200 && response.type === 'basic') {
          const clone = response.clone();
          caches.open(CACHE_NAME).then((cache) => cache.put(event.request, clone));
        }
        return response;
      }).catch(() => caches.match('./index.html'));
    })
  );
});
