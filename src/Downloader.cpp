#include "Downloader.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <SD.h>
#include <stdio.h>

#include "AudioConfig.h"
#include "SdLibrary.h"
#include "WaitingTlsClient.h"

namespace {
constexpr uint32_t kTimeoutMs = 10000;
constexpr size_t kUrlLen = 320;
constexpr size_t kPathLen = 96;             // "/music/" + folder + "/" + file, 39 chars each
constexpr size_t kFileBufferBytes = 4096;   // whole sectors per SD write

// What writeToStream() writes into. It remembers why it refused a block, because HTTPClient
// reports a cut connection, a failed write and a cancel with the same error code.
class FileSink : public Stream {
public:
  FileSink(File& file, Downloader::Progress cb, void* ctx) : file(file), cb(cb), ctx(ctx) {}
  size_t write(const uint8_t* data, size_t len) override {
    if (result != DownloadResult::Ok) return 0;  // HTTPClient retries a short write once
    if (file.write(data, len) != len) {
      result = DownloadResult::SdWrite;
      return 0;
    }
    bytes += len;
    if (cb && !cb(ctx, bytes)) {
      result = DownloadResult::Cancelled;
      return 0;
    }
    return len;
  }
  size_t write(uint8_t b) override { return write(&b, 1); }
  int available() override { return 0; }  // write-only
  int read() override { return -1; }
  int peek() override { return -1; }

  uint32_t bytes = 0;
  DownloadResult result = DownloadResult::Ok;

private:
  File& file;
  Downloader::Progress cb;
  void* ctx;
};
}  // namespace

namespace {
// <dir>/<NN> - <title>.<ext>
void trackPath(const Track& t, uint8_t number, const char* dir, const char* ext, char* out) {
  char title[kIdLen - 9];  // the SD list keeps names in Track::id: minus "NN - " and ".mp3"
  sdSafeName(t.title, title, sizeof(title));
  snprintf(out, kPathLen, "%s/%02u - %s.%s", dir, number, title, ext);
}
}  // namespace

bool Downloader::saved(const Track& t, uint8_t number, const char* dir) {
  char path[kPathLen];
  trackPath(t, number, dir, "mp3", path);
  return SD.exists(path);
}

DownloadResult Downloader::track(const Track& t, uint8_t number, const char* dir, Progress cb,
                                 void* ctx) {
  char path[kPathLen], part[kPathLen];
  trackPath(t, number, dir, "mp3", path);
  trackPath(t, number, dir, "part", part);
  if (SD.exists(path)) {
    log_i("download: skipped, already there: %s", path);
    return DownloadResult::Skipped;
  }

  DownloadResult result = fetch(t.id, part, cb, ctx);
  if (result == DownloadResult::Ok && !SD.rename(part, path)) result = DownloadResult::SdWrite;
  if (result != DownloadResult::Ok) SD.remove(part);
  log_i("download: %s, %s, min heap %lu", downloadResultName(result), path, ESP.getMinFreeHeap());
  return result;
}

DownloadResult Downloader::fetch(const char* trackId, const char* path, Progress cb, void* ctx) {
  char url[kUrlLen];
  if (!client.streamUrl(trackId, kDownloadMaxBitRate, url, sizeof(url))) {
    return DownloadResult::Network;
  }
  WaitingTlsClient tls;
  tls.useBuiltinCACertBundle();  // same real validation as NavidromeClient
  HTTPClient http;  // HTTP/1.1: with 1.0 and no length, a cut connection looks like the end
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  if (!http.begin(tls, url)) return DownloadResult::Network;
  const char* keys[] = {"Content-Type", "Transfer-Encoding"};
  http.collectHeaders(keys, 2);
  const int status = http.GET();
  if (status != 200) {
    log_w("download: HTTP %d (%s)", status, status < 0 ? http.errorToString(status).c_str() : "");
    http.end();
    return DownloadResult::Network;
  }
  // Subsonic errors come as HTTP 200 with a JSON body: never save those as a song
  const String type = http.header("Content-Type");
  const bool chunked = http.header("Transfer-Encoding").equalsIgnoreCase("chunked");
  if (!type.startsWith("audio/mpeg") || (http.getSize() <= 0 && !chunked)) {
    log_w("download: rejected, type \"%s\", length %d, chunked %d", type.c_str(), http.getSize(),
          chunked);
    http.end();
    return DownloadResult::Network;
  }

  File file = SD.open(path, FILE_WRITE);
  if (!file) {
    log_w("download: can't create %s", path);
    http.end();
    return DownloadResult::SdWrite;
  }
  file.setBufferSize(kFileBufferBytes);
  FileSink sink(file, cb, ctx);
  const uint32_t start = millis();
  const int sent = http.writeToStream(&sink);
  http.end();
  file.close();
  const uint32_t ms = millis() - start;
  if (sink.result != DownloadResult::Ok) return sink.result;
  if (sent <= 0) {
    log_w("download: cut at byte %lu (%s)", sink.bytes, http.errorToString(sent).c_str());
    return DownloadResult::Network;
  }
  // close() can't report a failed flush, so check that everything reached the card
  file = SD.open(path);
  const size_t saved = file ? file.size() : 0;
  if (saved != sink.bytes) {
    log_w("download: %u of %lu bytes on the card", saved, sink.bytes);
    return DownloadResult::SdWrite;
  }
  log_i("download: %lu bytes in %lu ms = %lu kbps", sink.bytes, ms,
        ms ? (uint32_t)(sink.bytes * 8ULL / ms) : 0);
  return DownloadResult::Ok;
}
