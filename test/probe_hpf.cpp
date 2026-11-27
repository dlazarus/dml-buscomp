// probe_hpf: el HPF de sidechain debe reducir la GR con contenido grave.
// Escenario: seno 100 Hz y 50 Hz a -3 dBFS (10:1, A0.1, R0.1), GR de régimen
// con HPF OFF vs 60/105/185 Hz.
#include <cstdio>
#include <cmath>
#include <string>
#include "dsp.h"

static double regimeGr(int hpfIdx, double freq) {
  GCompDSP d; d.setSampleRate(44100);
  d.ratio = 2; d.atk = 0; d.rel = 0; d.hpf = hpfIdx;
  double amp = std::pow(10.0, -3.0 / 20.0), gr = 0;
  for (int i = 0; i < 44100 * 2; ++i) {
    double x = amp * std::sin(2 * M_PI * freq * i / 44100.0);
    gr = d.updateDetector(x, x);
  }
  return gr;
}

int main() {
  for (double f : {100.0, 60.0, 50.0, 1000.0}) {
    printf("%5.0f Hz:", f);
    for (int h = 0; h < 6; ++h)
      printf("  HPF%-4s %5.2f", h == 0 ? "OFF" : std::to_string((int)HPF_HZ[h]).c_str(),
             regimeGr(h, f));
    printf("\n");
  }
  return 0;
}
