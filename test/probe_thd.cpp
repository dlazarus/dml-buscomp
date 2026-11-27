// probe_thd: THD del modelo VCA con GR profunda (10:1, -6 dBFS -> GR ~11.6 dB).
// Objetivo hardware: ~ -75 dB, casi todo 2º armónico (gyraf).
#include <cstdio>
#include <cmath>
#include <vector>
#include "dsp.h"

int main() {
  GCompDSP d; d.setSampleRate(44100);
  d.ratio = 2; d.atk = 0; d.rel = 0;           // 10:1, A 0.1 ms, R 0.1 s
  std::vector<double> buf;
  int N = 44100 * 2;
  for (int i = 0; i < N; ++i) {
    double x = std::pow(10.0, -6.0 / 20.0) * std::sin(2 * M_PI * 1000 * i / 44100.0);
    double gr = d.updateDetector(x, x);
    double L = x, R = x; d.processOne(L, R, gr);
    buf.push_back(L);
  }
  auto ampAt = [&](double f) {
    int n = 44100; size_t off = buf.size() - n;
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) {
      double ph = 2 * M_PI * f * i / 44100.0;
      re += buf[off + i] * std::cos(ph); im -= buf[off + i] * std::sin(ph);
    }
    return 2.0 * std::sqrt(re * re + im * im) / n;
  };
  double a1 = ampAt(1000), a2 = ampAt(2000), a3 = ampAt(3000);
  auto db = [](double v) { return 20 * std::log10(std::max(v, 1e-15)); };
  printf("H2 %.1f dB | H3 %.1f dB | THD %.1f dB (objetivo ~ -75 dB, H2 dominante)\n",
         db(a2 / a1), db(a3 / a1), db(std::sqrt(a2 * a2 + a3 * a3) / a1));
  return 0;
}
