# Known issues

## Library requests sometimes fail with `JSON IncompleteInput`

- **Status:** fixed 2026-12-25 by `WaitingStream` in `src/NavidromeClient.cpp`
- **Cause:** in core 3.3.13, `NetworkClientSecure::read()` returns -1 when no TLS data has arrived *yet*, and `NetworkClient::readBytes()` treats that as an error and stops. Any gap between packets cut the JSON short.
- **Check:** `getArtists` over 20 boots each: 4 failures with the old reader, 0 with the new one.
- Applies to anything else that calls `readBytes()` on a `NetworkClientSecure`. The MP3 stream doesn't.

## Navidrome streams sometimes stall and stop

- **Status:** probably fixed 2026-12-25 by `WiFi.setSleep(false)` in `src/WifiLink.cpp`. Not proven: no stall was caught while the links were monitored. Reopen if it comes back.
- **Symptom:** the sound cuts out, Now Playing shows "Error: connection", and playback stops with no auto-advance. `p` restarts the track from 0:00. Log: `read(): stream: stalled 5000 ms at byte N`.
- **Frequency:** 2 stalls in 18:42 of streaming: 128 kbps at 1:25 of track 1, and 128 kbps at 2:22 of track 2. None in 10:03 at 192 kbps. Too few runs to blame the bitrate. SPEC 04's idle runs had no failures.
- **Known:** the buffer was 99% full until about 3-8 s before each error, then drained with no new data; decoding was keeping up. Free heap rose by ~12 KB at the same time, which hints that no data was waiting in the network stack. No WiFi disconnect was logged. RSSI at track start was -66 to -70 dBm in the runs that stalled and -58 dBm in the clean one.
- **Where:** `HttpsStreamSource::read()` waits `kStallMs` (5 s) for data, blocking the main loop, and then gives up.
- **Likely cause:** WiFi power save (on by default) on the board. Pings to the board every 0.5 s during one stream, switching it every 45 s: 36 of 270 lost with it on, 3 of 270 with it off; median reply 24-48 ms vs 6 ms.
- **20 min streams at 128 kbps, checked every second from a PC:**

| Power save | Stalls | Pings lost: board | Router | Server connections lost | RSSI at track start |
|---|---|---|---|---|---|
| On | 0 | 138 of 1203 | 5 of 1203 | 0 of 1203 | -50 to -57 dBm |
| Off | 0 | 23 of 1203 | 6 of 1203 | 0 of 1203 | -67 to -78 dBm |

- **Cost:** more battery use while WiFi is on. SD playback turns WiFi off.
- **If it comes back:** the stall log line now includes the WiFi status and RSSI. Check those first, then the server or its proxy.
