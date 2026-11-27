// probe_ar: respuesta al escalón de nivel del modelo (attack y release),
// ajuste exponencial y comparación con los taus medidos del G384.
#include <cstdio>
#include <cmath>
#include <vector>
#include "dsp.h"

// ajusta tau (ms) a la cola de release: gr(t) = g0*exp(-t/tau)
static double fitTauMs(const std::vector<double> &gr, int i0, int i1, double dtms) {
  double sy = 0, st = 0, stt = 0, sty = 0; int n = 0;
  for (int i = i0; i < i1 && i < (int)gr.size(); ++i) {
    if (gr[i] < 0.3 || gr[i] > 12) continue;
    double y = std::log(gr[i]), t = i * dtms;
    sy += y; st += t; stt += t * t; sty += t * y; ++n;
  }
  if (n < 5) return -1;
  double slope = (n * sty - st * sy) / (n * stt - st * st);
  return slope < 0 ? -1.0 / slope : -1;
}

int main() {
  double fs = 44100;
  struct Cfg { const char *name; int ratio, atk, rel; };
  Cfg cfgs[] = {
    {"A0.1 R0.1 (single)", 2, 0, 0},
    {"A10  R0.3 (single)", 2, 4, 1},
    {"A10  R0.3 @10:1",    0, 4, 1},
    {"A10  AUTO @10:1",    0, 4, 4},
    {"A0.1 AUTO @4:1",     1, 0, 4},
  };
  for (auto &c : cfgs) {
    GCompDSP d; d.setSampleRate(fs);
    d.ratio = c.ratio; d.atk = c.atk; d.rel = c.rel;
    // burst 1 kHz -6 dBFS de 0.5 s, silencio despues 4 s
    std::vector<double> gr;
    int N = fs * 5;
    for (int i = 0; i < N; ++i) {
      double t = i / fs;
      double x = (t < 0.5) ? std::pow(10.0, -6.0 / 20.0) * std::sin(2 * M_PI * 1000 * t) : 0.0;
      gr.push_back(d.updateDetector(x, x));
    }
    // attack: tiempo hasta 63 % del plateau
    double plateau = gr[fs / 2];  // regimen a 0.25 s
    double t63 = 0;
    for (int i = 0; i < fs; ++i) if (gr[i] >= 0.632 * plateau) { t63 = i / fs * 1000; break; }
    // release desde fin del burst (0.5 s)
    double tau = fitTauMs(gr, fs / 2, N, 1000.0 / fs);
    printf("%-20s plateau %6.2f dB | t63 attack %7.2f ms | tau release %8.1f ms\n",
           c.name, plateau, t63, tau);
    if (c.rel == 4) {
      // forma AUTO en la cola: GR a dt tras el fin del burst
      double marks[] = {0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 3.5};
      printf("  AUTO cola:");
      for (double m : marks) printf(" +%.2fs=%.2f", m, gr[fs / 2 + (int)(m * fs)]);
      printf("\n");
    }
  }
  return 0;
}
