# Known issues

## Library requests sometimes fail with `JSON IncompleteInput`

- **Status:** open, cause unknown (found 2026-12-25, Waveshare board)
- **Symptom:** the UI shows "Bad response"; the log shows `get(): getArtists: JSON IncompleteInput`. Can happen at boot. `d` (retry) eventually works.
- **Frequency:** 4 of 12 requests over three test runs: `getArtists` three times, `getAlbum` once. The same requests succeeded on retry, so it isn't tied to one album. RSSI was about -62 dBm. The MP3 stream wasn't affected.
- **Where:** `NavidromeClient::get()`, which parses straight from `http.getStream()` over TLS (HTTP/1.0, no chunking).
- **Suspects (not verified):** the connection closes early, or a stream read returns "no data" before the rest of the TLS data arrives and ArduinoJson takes it as the end.
- **Next step:** log bytes received vs `Content-Length` and the time spent when it fails, then fix the cause. A blind retry would only hide it.

## Navidrome streams sometimes stall and stop

- **Status:** open, cause unknown (found 2026-12-25, Waveshare board)
- **Symptom:** the sound cuts out, Now Playing shows "Error: connection", and playback stops with no auto-advance. `p` restarts the track from 0:00. Log: `read(): stream: stalled 5000 ms at byte N`.
- **Frequency:** 2 stalls in 18:42 of streaming: 128 kbps at 1:25 of track 1, and 128 kbps at 2:22 of track 2. None in 10:03 at 192 kbps. Too few runs to blame the bitrate. SPEC 04's idle runs had no failures.
- **Known:** the buffer was 99% full until about 3-8 s before each error, then drained with no new data; decoding was keeping up. Free heap rose by ~12 KB at the same time, which hints that no data was waiting in the network stack. No WiFi disconnect was logged. RSSI at track start was -66 to -70 dBm in the runs that stalled and -58 dBm in the clean one.
- **Where:** `HttpsStreamSource::read()` waits `kStallMs` (5 s) for data, blocking the main loop, and then gives up.
- **Suspects (not verified):** weak WiFi, the server or its proxy pausing the transfer, or (less likely, given the heap) TLS data that arrived but isn't reported by `available()`. May share a cause with `JSON IncompleteInput`.
- **Next step:** log RSSI and the TLS/socket state at the moment of the stall, and stream the same track to a PC at the same time to see whether the server pauses too.
