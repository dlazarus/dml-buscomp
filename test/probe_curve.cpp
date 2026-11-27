// probe_curve: curva estática DEL MODELO (senoides en régimen) y su
// consistencia con los anclajes del fit (c,w por ratio, docs/CALIBRACION.md).
// La comparación contra el hardware vive en probe_dataset.
#include <cstdio>
#include <cmath>
#include "dsp.h"

int main() {
  GCompDSP d; d.setSampleRate(44100);
  for (int r = 0; r < 3; ++r) {
    printf("--- ratio %g: rodilla c=%.1f w=%.1f | modelo en regimen ---\n",
           RATIO_V[r], GCompDSP::C_KNEE[r], GCompDSP::W_KNEE[r]);
    double prevGr = 0, slopeWorst = 1e9;
    for (int k = 0; k <= 21; ++k) {
      double inDb = -42 + 2.0 * k;
      GCompDSP t = d; t.ratio = r; t.atk = 0; t.rel = 0;
      double amp = std::pow(10.0, inDb / 20.0), gr = 0;
      for (int i = 0; i < 44100 * 2; ++i) {
        double x = amp * std::sin(2 * M_PI * 1000 * i / 44100.0);
        gr = t.updateDetector(x, x);
      }
      // pendiente local esperada -> (1-1/r) en régimen; comprobar convergencia
      if (k > 0 && inDb > GCompDSP::C_KNEE[r] + 4 * GCompDSP::W_KNEE[r]) {
        double sl = (gr - prevGr) / 2.0, exp_ = 1.0 - 1.0 / RATIO_V[r];
        slopeWorst = std::min(slopeWorst, sl / exp_);
      }
      prevGr = gr;
      printf("  in %6.1f dB -> GR %6.2f dB\n", inDb, gr);
    }
    // GR en el centro de la rodilla debe ser ~ rp*w*ln2
    GCompDSP t = d; t.ratio = r; t.atk = 0; t.rel = 0;
    double gr0 = 0, amp = std::pow(10.0, GCompDSP::C_KNEE[r] / 20.0);
    for (int i = 0; i < 44100 * 2; ++i) gr0 = t.updateDetector(amp, amp);
    double expect = (1 - 1.0 / RATIO_V[r]) * GCompDSP::W_KNEE[r] * std::log(2.0);
    printf("  rodilla: GR(c)=%.2f (esperado %.2f) | min pendiente/ratio=%.3f\n",
           gr0, expect, slopeWorst);
  }
  // umbral: thr=+10 debe desplazar la rodilla +10 dB
  {
    GCompDSP t; t.ratio = 0; t.atk = 0; t.rel = 0; t.thrDb = 10;  // 2:1
    double amp = std::pow(10.0, (GCompDSP::C_KNEE[0] + 10) / 20.0), gr = 0;
    for (int i = 0; i < 44100 * 2; ++i) gr = t.updateDetector(amp, amp);
    double expect = 0.5 * GCompDSP::W_KNEE[0] * std::log(2.0);
    printf("--- thr +10: rodilla desplazada OK? GR=%.2f (esperado %.2f)\n", gr, expect);
  }
  return 0;
}
