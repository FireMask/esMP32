# Known issues

## Library requests sometimes fail with `JSON IncompleteInput`

- **Status:** open, cause unknown (found 2026-12-25, Waveshare board)
- **Symptom:** the UI shows "Bad response"; the log shows `get(): getArtists: JSON IncompleteInput`. Can happen at boot. `d` (retry) eventually works.
- **Frequency:** 4 of 12 requests over three test runs: `getArtists` three times, `getAlbum` once. The same requests succeeded on retry, so it isn't tied to one album. RSSI was about -62 dBm. The MP3 stream wasn't affected.
- **Where:** `NavidromeClient::get()`, which parses straight from `http.getStream()` over TLS (HTTP/1.0, no chunking).
- **Suspects (not verified):** the connection closes early, or a stream read returns "no data" before the rest of the TLS data arrives and ArduinoJson takes it as the end.
- **Next step:** log bytes received vs `Content-Length` and the time spent when it fails, then fix the cause. A blind retry would only hide it.
