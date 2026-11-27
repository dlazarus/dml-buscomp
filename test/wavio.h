#pragma once
// Lector/escritor WAV mínimo para los probes: PCM 16/24-bit e IEEE float 32.
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <cmath>
#include <string>

struct Wav {
  int fs = 44100, ch = 1;
  std::vector<double> x;   // entrelazado si ch>1
  bool ok = false;
};

inline Wav wavRead(const std::string &path) {
  Wav w;
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return w;
  char riff[4];
  if (fread(riff, 4, 1, f) != 1 || memcmp(riff, "RIFF", 4)) { fclose(f); return w; }
  fseek(f, 12, SEEK_SET);
  int tag = 0, ch = 1, bits = 0; uint32_t fs = 44100;
  std::vector<uint8_t> data;
  while (true) {
    char cid[4]; uint32_t csz = 0;
    if (fread(cid, 4, 1, f) != 1) break;
    if (fread(&csz, 4, 1, f) != 1) break;
    std::vector<uint8_t> body(csz);
    size_t got = fread(body.data(), 1, csz, f);
    if (!memcmp(cid, "fmt ", 4) && got >= 16) {
      tag = body[0] | body[1] << 8; ch = body[2] | body[3] << 8;
      fs = body[4] | (uint32_t)body[5] << 8 | (uint32_t)body[6] << 16 | (uint32_t)body[7] << 24;
      bits = body[14] | body[15] << 8;
    } else if (!memcmp(cid, "data", 4)) {
      body.resize(got);
      data = std::move(body);
    }
    if (csz & 1) fseek(f, 1, SEEK_CUR);
  }
  fclose(f);
  w.fs = fs; w.ch = ch;
  size_t n = data.size();
  if (tag == 3 && bits == 32) {
    size_t ns = n / 4;
    std::vector<float> f(ns);
    if (ns) memcpy(f.data(), data.data(), ns * 4);
    w.x.resize(ns);
    for (size_t i = 0; i < ns; ++i) w.x[i] = f[i];
  } else if (tag == 1 && bits == 24) {
    w.x.resize(n / 3);
    for (size_t i = 0; i + 3 <= n; i += 3) {
      int64_t v = data[i] | (int64_t)data[i + 1] << 8 | (int64_t)data[i + 2] << 16;
      if (v & (1 << 23)) v -= (1 << 24);
      w.x[i / 3] = (double)v / (1 << 23);
    }
  } else if (tag == 1 && bits == 16) {
    w.x.resize(n / 2);
    for (size_t i = 0; i + 2 <= n; i += 2) {
      int16_t v = (int16_t)(data[i] | data[i + 1] << 8);
      w.x[i / 2] = v / 32768.0;
    }
  } else return w;
  w.ok = true;
  return w;
}

// amplitud pico por ventana de win muestras (para envolvente de tonos)
inline double peakNear(const std::vector<double> &x, size_t at, size_t win) {
  double p = 0; size_t a = at > win ? at - win : 0, b = std::min(x.size(), at + win);
  for (size_t i = a; i < b; ++i) p = std::max(p, std::fabs(x[i]));
  return p;
}
inline double db2lin(double db) { return std::pow(10.0, db / 20.0); }
