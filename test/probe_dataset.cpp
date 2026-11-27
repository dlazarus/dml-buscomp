// probe_dataset: VERDAD DE CAMPO — compara la GR del modelo con la tensión de
// control (CV) medida en el G384 (data/cal, subset p000/p009/p018/p087).
// Uso:  ./build/probe_dataset [dirDatos]     (por defecto "data/cal")
// Targets (ESPEC §6): rampas |ΔGR|<0.5 dB (2:1/4:1) y <0.3 (10:1);
// bursts: ataque, meseta y colas dentro de ~1 dB; AUTO: forma de la cola.
#include <cstdio>
#include <cmath>
#include <string>
#include <algorithm>
#include <vector>
#include "dsp.h"
#include "wavio.h"

struct Perm { const char *p; int ratio, atk, rel; };  // rel 4 = AUTO
static Perm PERMS[] = {
  {"p000", 0, 0, 0},   // 2:1, A0.1, R0.1
  {"p009", 1, 0, 0},   // 4:1
  {"p018", 2, 0, 0},   // 10:1
  {"p087", 2, 4, 4},   // 10:1, A10, AUTO
};

static double meanAbs(const std::vector<double> &a, const std::vector<double> &b,
                      size_t i0, size_t i1, double &mx) {
  double s = 0; mx = 0; int n = 0;
  for (size_t i = i0; i < i1 && i < a.size() && i < b.size(); ++i) {
    double e = std::fabs(a[i] - b[i]); s += e; mx = std::max(mx, e); ++n;
  }
  return n ? s / n : 0;
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "data/cal";
  Wav ramp = wavRead(dir + "/audio_in/ramp_1000Hz.wav");
  if (!ramp.ok) { dir = "../data/cal"; ramp = wavRead(dir + "/audio_in/ramp_1000Hz.wav"); }
  if (!ramp.ok) { printf("no puedo leer data/cal/audio_in/ramp_1000Hz.wav\n"); return 1; }

  for (auto &pm : PERMS) {
    // --- rampa: curva estática cuasi-estática ---
    Wav cv = wavRead(dir + "/cv/" + pm.p + "/ramp_1000Hz_" + pm.p + ".wav");
    if (cv.ok) {
      double base = 0; { int n = 0; double s = 0;
        for (int i = 0; i < cv.fs; ++i) { s += cv.x[i]; } base = s / cv.fs; }
      GCompDSP d; d.setSampleRate(cv.fs); d.ratio = pm.ratio; d.atk = pm.atk; d.rel = pm.rel;
      std::vector<double> gr(cv.x.size());
      for (size_t i = 0; i < cv.x.size(); ++i)
        gr[i] = d.updateDetector(ramp.x[i], ramp.x[i]);
      std::vector<double> hw(cv.x.size());
      for (size_t i = 0; i < cv.x.size(); ++i) hw[i] = -(cv.x[i] - base);
      // ventana util: desde que la rampa pasa de -45 dBFS (t>1.9s) hasta el final
      size_t i0 = (size_t)(2.0 * cv.fs); double mx = 0;
      double me = meanAbs(gr, hw, i0, gr.size(), mx);
      printf("%s ramp: err medio %.3f dB | max %.2f dB (objetivo <0.5/<0.3)\n", pm.p, me, (double)mx);
    }
    // --- bursts: A/R ---
    const char *names[] = {"burst_1000Hz_0.01sec", "burst_1000Hz_0.1sec", "burst_1000Hz_1sec"};
    for (const char *nm : names) {
      Wav in = wavRead(dir + "/audio_in/" + nm + ".wav");
      Wav cv = wavRead(dir + "/" + std::string("cv/") + pm.p + "/" + nm + "_" + pm.p + ".wav");
      if (!in.ok || !cv.ok) continue;
      double base = 0; { std::vector<double> tail(cv.x.end() - cv.fs, cv.x.end());
        std::sort(tail.begin(), tail.end()); base = tail[tail.size()/2]; }
      GCompDSP d; d.setSampleRate(cv.fs); d.ratio = pm.ratio; d.atk = pm.atk; d.rel = pm.rel;
      std::vector<double> gr(cv.x.size());
      for (size_t i = 0; i < cv.x.size(); ++i)
        gr[i] = d.updateDetector(in.x[i], in.x[i]);
      std::vector<double> hw(cv.x.size());
      for (size_t i = 0; i < cv.x.size(); ++i) hw[i] = -(cv.x[i] - base);
      // onset: primer cruce hw>0.5
      size_t k0 = 0; while (k0 < hw.size() && hw[k0] < 0.5) ++k0;
      double flen = 0; // duracion del burst
      if (!strcmp(nm, "burst_1000Hz_0.01sec")) flen = 0.01;
      else if (!strcmp(nm, "burst_1000Hz_0.1sec")) flen = 0.1;
      else flen = 1.0;
      double mx1, e1 = meanAbs(gr, hw, k0, k0 + (size_t)(flen * cv.fs), mx1);      // durante
      double mx2, e2 = meanAbs(gr, hw, k0 + (size_t)(flen * cv.fs),
                               k0 + (size_t)((flen + 2.0) * cv.fs), mx2);          // cola 2 s
      printf("%s %-20s err meseta/ataque %.3f dB (max %.2f) | cola 2s %.3f dB (max %.2f)\n",
             pm.p, nm + 7, e1, mx1, e2, mx2);
    }
  }
  return 0;
}
