// probe_meter: balística de la aguja — escalón 0->10 dB de GR: sobrecurso,
// tiempo de asentamiento y lectura en régimen. Objetivo: spec VU real
// (IEC 60268-17): 99% en ~300 ms electrico, sobrecurso 1-1.5%, aguja ~1.1 Hz.
#include <cstdio>
#include <cmath>
#include "dsp.h"

int main() {
  GCompDSP d; d.setSampleRate(44100);
  // forzar GR~10 dB constante: señal por encima de la rodilla 10:1
  d.ratio = 2; d.atk = 0; d.rel = 0;
  double amp = 1.0;  // 0 dBFS -> GR ~17; usamos nivel para ~10 dB: -10.5 dBFS
  amp = std::pow(10.0, -10.7 / 20.0);
  double peak = 0; int iSettle = -1; double prev = 0;
  for (int i = 0; i < 44100 * 4; ++i) {
    double x = amp * std::sin(2 * M_PI * 1000 * i / 44100.0);
    double gr = d.updateDetector(x, x);
    d.updateMeter(gr);
    if (i < 44100 / 2) continue;         // dejamos que la GR entre
    peak = std::max(peak, d.ndlX);
    double steady = d.meter;
    if (iSettle < 0 && std::fabs(d.ndlX - steady) < 0.05 * steady && i > 44100)
      ; // (asentamiento se mide abajo de forma robusta)
    (void)prev; (void)steady;
    if (i % 4410 == 0)
      printf("t+%.2fs aguja %6.2f dB (GR %.2f, meter %.2f)\n",
             (i - 44100 / 2) / 44100.0, d.ndlX, gr, d.meter);
  }
  // métricas: valor final del meter, sobrecurso y tiempo de asentamiento
  double finalV = d.meter;
  double over = (peak - finalV) / finalV * 100.0;
  int settle = -1;
  d.ndlX = 0; d.ndlV = 0;   // segunda corrida para medir asentamiento sin historial
  double lastOut = 1e9;
  for (int i = 0; i < 44100 * 4; ++i) {
    double x = amp * std::sin(2 * M_PI * 1000 * i / 44100.0);
    double gr = d.updateDetector(x, x);
    d.updateMeter(gr);
    if (i > 44100 && std::fabs(d.ndlX - d.meter) > 0.2) lastOut = i;
    if (lastOut < 1e8 && settle < 0) settle = i;
  }
  printf("final %.2f dB | sobrecurso %.1f %% | ultimo cruce ±0.2dB en t+%.2fs\n",
         finalV, over, (lastOut < 1e8 ? lastOut / 44100.0 : -1.0));
  return 0;
}
