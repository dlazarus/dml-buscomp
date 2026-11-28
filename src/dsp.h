#pragma once
// ---------------------------------------------------------------------------
// Apolo G-Comp — modelo caja-blanca del compresor de bus SSL 4000 (E/G).
// Calibrado contra el dataset de tensión de control G384 (Thompson &
// Heilemann 2026, data/cal) y docs/CIRCUITO.md. Una instancia por plugin.
//
// Cadena (ESPEC §3):
//   detección: max(|L|,|R|) true-peak tras HPF de sidechain -> dB ->
//     envolvente rápida (attack; release tau_simple o tau_fast en AUTO)
//     + envolvente lenta solo en AUTO (release 5.1 s, carga lenta)
//   estática: rodilla log-dominó  GR = (1-1/r)·w·ln(1+exp((lev-c)/w))
//     anclajes c = [-28.9, -22.1, -18.8] dB, w = [1.2, 1.2, 0.4] dB
//     (fit rms 0.29/0.08/0.06 dB sobre las rampas p000/p009/p018)
//   VCA: out = in · 10^((makeup - GR)/20), con H2 proporcional a GR
//   GR compartida L/R (sidechain "dominante", documentación SSL oficial)
// ---------------------------------------------------------------------------
#include <cmath>
#include <algorithm>
#include <cstring>
#include "params.h"

// --- utilidades dB -----------------------------------------------------------
static inline double lin2db(double v) { return 20.0 * std::log10(std::max(v, 1e-9)); }

// ---------------------------------------------------------------------------
// Oversampling x4 (misma red polifásica que el Neve 1073: Blackman 256 taps,
// corte 21.9 kHz rel. a 192 kHz; ganancia DC 1 => paso unity).
// ---------------------------------------------------------------------------
struct OS4 {
  static constexpr int NT = 256, PH = 4, PK = 64;
  static const double *H() {
    static const double *const h = [] {
      static double h[NT];
      const double fc = 21900.0 / (4.0 * 48000.0);
      for (int i = 0; i < NT; ++i) {
        double t = i - (NT - 1) / 2.0;
        double s = (t == 0.0) ? 2.0 * fc : std::sin(2.0 * M_PI * fc * t) / (M_PI * t);
        double w = 0.42 - 0.5 * std::cos(2.0 * M_PI * i / (NT - 1)) +
                   0.08 * std::cos(4.0 * M_PI * i / (NT - 1));
        h[i] = s * w;
      }
      double g = 0; for (double v : h) g += v;
      for (double &v : h) v /= g;
      return h;
    }();
    return h;
  }
  double xh[PK] = {}, vr[NT] = {};
  int xw = 0, vw = 0;
  void reset() { std::fill(xh, xh + PK, 0.0); std::fill(vr, vr + NT, 0.0); xw = vw = 0; }
  template <class F>
  inline double run(double x, const F &shape) {
    xh[xw] = x;
    const double *h = H();
    for (int p = 0; p < PH; ++p) {
      double v = 0; const double *hp = h + p;
      for (int k = 0; k < PK; ++k) v += hp[k * PH] * xh[(xw - k + PK) & (PK - 1)];
      vr[vw] = shape(v * PH);
      vw = (vw + 1) & (NT - 1);
    }
    xw = (xw + 1) & (PK - 1);
    double y = 0;
    for (int j = 0; j < NT; ++j) y += h[j] * vr[(vw - 1 - j + NT) & (NT - 1)];
    return y;
  }
};

struct GCompDSP {
  double fs = 44100.0;

  // --- controles (valores físicos; los pone plugin.cpp desde CLAP) ----------
  double thrDb = 0.0;      // control THRESHOLD, -20..+20 dB
  double mkDb = 0.0;       // control MAKE UP, -5..+15 dB
  int atk = 4;             // detent attack 0..5
  int rel = 4;             // detent release 0..4 (4 = AUTO)
  int ratio = 1;           // detent 0..2 -> 2/4/10
  int hpf = 0;             // detent 0..5 (0 = OFF)
  bool bypass = false;     // IN apagado
  bool os = false;         // oversampling x4

  // --- constantes calibradas (ver docs/CALIBRACION.md) ----------------------
  // Anclaje/rodilla de la curva estática por ratio (fit de rampas del dataset)
  // Referencia nominal del usuario: 0 VU = -18 dBFS = +4 dBu. El knob 0 del
  // hardware caía (en la escala del dataset) a -22.1 dBFS a 4:1; desplazamos
  // +4.1 dB para que KNOB 0 = UMBRAL -18 dBFS a 4:1. Las diferencias medidas
  // entre ratios se conservan (a knob 0: 2:1 -> -24.8, 10:1 -> -14.7 dBFS).
  // Solo lo aplica el plugin; las sondas de calibración usan refShift=0.
  static constexpr double NOM_REF_SHIFT = 4.1;
  double refShift = 0.0;
  static constexpr double C_KNEE[3] = { -28.9, -22.1, -18.8 };
  static constexpr double W_KNEE[3] = { 1.2, 1.2, 0.4 };
  // taus RC medidos del G384 (metadata_comp_vals), en segundos
  static constexpr double TAU_A[6] = { 0.385e-3, 1.269e-3, 3.854e-3,
                                       12.69e-3, 38.54e-3, 126.9e-3 };
  static constexpr double TAU_R[4] = { 84.6e-3, 126.9e-3, 263.2e-3, 564.0e-3 };
  // --- AUTO release: red de dos polos ajustada contra las CV de p087
  // (fit: cola 1 s = 0.325·exp(-t/0.050) + 0.675·exp(-t/4.5), rms 0.01 dB;
  //  carga = 0.835·ramaRápida + 0.165·ramaLenta, taus de carga 3.8 ms y 1.4 s)
  static constexpr double TAU_AF = 50.0e-3;   // polo rápido (91k·470n + ajuste fit)
  static constexpr double TAU_AS = 4.5;       // polo lento (750k·6.8µ=5.1 -> fit 4.5)
  static constexpr double AUF_WF = 0.835;     // pesos fijos del nodo (misma red
  static constexpr double AUF_WS = 0.165;     //  en carga y en reposo)
  static constexpr double AUF_CHS = 1.4;      // tau de carga de la rama lenta
  static constexpr double AUF_A = 1.3;        // share rápido A = 1 - 1.3·v/T
  // factores de ajuste frente al RC nominal
  static constexpr double K_ATT = 1.2;  // attack lazo cerrado: tau_eff = tau·K/ratio
                                        // (p087: detent 10 ms @10:1 -> ~4.6 ms real)
  static constexpr double K_REL = 1.13; // release simple (p018: 84.6 RC -> ~96 ms real)
  // THD del VCA con GR profunda ≈ -75 dB, casi todo 2º armónico (gyraf):
  // H2 = VH2·(gr/20)·a/2  -> con a≈0.13 (-6 dBFS post-ganancia) y gr=11: 1.8e-4
  static constexpr double VCA_H2 = 4.7e-3;
  // capacidad HF del nodo CV antes del VCA: suaviza el rizado del rectificador
  // (sin esto, el rizado a 2·f modula la ganancia y crea un H3 falso grande)
  static constexpr double CV_TAU = 1.0e-3;

  // --- estado ----------------------------------------------------------------
  double scXp[2] = {}, scYp[2] = {};  // HPF sidechain 1er orden por canal
  // polo único: tensión del condensador expresada como GR (dB): carga hacia
  // curve(lev) con tau_a mientras conduce el rectificador; fuga exponencial
  // con tau_r cuando no conduce (el dato CV muestra decaimiento exp. en dB)
  double grv = 0.0;
  // modo AUTO: dos polos con pesos fijos
  double uA = 0, vA = 0;              // ramas rápida/lenta (dB)
  double pk = -200.0;                 // peak-hold del rectificador (dB)
  double lastT = 0;                   // último target durante carga (para A)
  int relCnt = 0;                     // muestras sin conducir (fin de evento)
  bool inRelA = false;                // AUTO en modo release (latch)
  double gr0A = 0, AA = 0, mFA = 1, mSA = 1;  // GR0, share, multiplicadores
  double grSm = 0.0, kSm = 0.0;       // CV filtrada para la ganancia (no meter)
  double gSle = 1.0, kSle = 0.0;      // rampa de ganancia anti-clic (~2 ms)
  double meter = 0.0;                 // GR suavizada para aguja (dB)
  double ndlX = 0.0, ndlV = 0.0;      // aguja: posición y velocidad
  OS4 osL, osR;
  // dip anti-click al conmutar OS (como el Neve): 0 estable, 1 baja, 3 warmup, 2 sube
  bool osState = false; int fph = 0, fc = 0;
  static const int FLEN = 64, WARM = 24;   // dip ~3 ms; FIR pre-calentado => sin 2º hueco
  double curEnv = 1.0;

  void setSampleRate(double sr) { fs = sr; kSm = 1.0 - std::exp(-1.0 / (sr * CV_TAU));
    kSle = 1.0 - std::exp(-1.0 / (sr * 2.0e-3)); }
  void reset() {
    scXp[0] = scXp[1] = scYp[0] = scYp[1] = 0;
    grv = 0; grSm = 0;
    uA = vA = 0; pk = -200.0; lastT = 0; relCnt = 0; inRelA = false;
    gr0A = 0; AA = 0; mFA = mSA = 1; meter = 0; ndlX = ndlV = 0; gSle = 1.0;
    osL.reset(); osR.reset();
  }
  // al cargar estado con OS=1: sincronizar sin dip
  void syncOS(bool wantOs) { osState = wantOs; os = wantOs; fph = 0; fc = 0; curEnv = 1.0;
                             osL.reset(); osR.reset(); }

  // curva estática: lev dBFS (con HPF ya aplicado), devuelve GR>=0 dB
  inline double curve(double lev) const {
    double rp = 1.0 - 1.0 / RATIO_V[ratio];
    double w = W_KNEE[ratio];
    double c = C_KNEE[ratio] + thrDb + refShift;
    double x = (lev - c) / w;
    if (x > 40) return rp * (lev - c);
    if (x < -40) return 0.0;
    return rp * w * std::log1p(std::exp(x));
  }

  inline double hpfCoef() const {
    double f = HPF_HZ[hpf];
    if (f <= 0) return 0.0;
    return 1.0 / (1.0 + 2.0 * M_PI * f / fs);   // a de un HPF de 1er orden
  }

  // tau de attack efectivo (lazo cerrado ~ tau·K/ratio con suelo ~0.2 ms por
  // retardo del rectificador; ver CIRCUITO §4 y probe_dataset)
  static constexpr double ATK_FLOOR = 0.2e-3;
  inline double tauAttack() const {
    return std::max(TAU_A[atk] * K_ATT / RATIO_V[ratio], ATK_FLOOR);
  }


  // una muestra: actualiza detector (compartido) y devuelve GR en dB (>=0)
  inline double updateDetector(double L, double R) {
    // HPF de sidechain (solo afecta a la detección)
    double a = hpfCoef();
    double sl = L, sr = R;
    if (a > 0) {
      sl = a * (scYp[0] + L - scXp[0]); scXp[0] = L; scYp[0] = sl;
      sr = a * (scYp[1] + R - scXp[1]); scXp[1] = R; scYp[1] = sr;
    }
    // true-peak dominante, en dB
    double lev = lin2db(std::max(std::fabs(sl), std::fabs(sr)));
    double dt = 1.0 / fs;
    double kA = 1.0 - std::exp(-dt / tauAttack());
    if (rel < 4) {
      double T = bypass ? -1.0 : curve(lev);
      if (T > grv) grv += (T - grv) * kA;          // conduce el rectificador
      else grv *= std::exp(-dt / (TAU_R[rel] * K_REL));  // fuga del condensador
      if (grv < 1e-6) grv = 0;
      return grv;
    }
    // ---- AUTO: dos polos + latch de evento (ajustado contra colas de p087:
    // 1 s: GR0=10.59, A=0.32, tau 50 ms/4.5 s -> cola 6.71/6.40/5.98 dB a
    // +200/+500/+800 ms (hw 6.71/6.40/5.98); 0.1 s: A=0.91 GR0=9.73 hw 9.78) ---
    double kPk = 1.0 - std::exp(-dt / ATK_FLOOR);
    if (lev > pk) pk += (lev - pk) * kPk;        // peak-hold del rectificador
    else pk -= dt * (8.686 / 0.050);             // fuga lineal en dB (RC 50 ms)
    double T = bypass ? -200.0 : curve(lev);
    double Tpk = bypass ? -200.0 : curve(pk);
    double grPrev = AUF_WF * uA + AUF_WS * vA;
    if (!inRelA) {
      // conducción: el pico instantáneo supera el nodo lento (= detector de
      // picos contra hold; también vale para sostenidos de onda compleja)
      if (T > vA && !bypass) {
        relCnt = 0;
        lastT = Tpk;
        if (T > uA) uA += (T - uA) * kA;         // u sigue el PICO (hold entre picos)
      } else if (++relCnt > 300 && lastT > 0.05) {
        // ~7 ms sin conducir = fin real del evento: latch con share rápido
        // A = 1 - AUF_A·v/lastT (program-dependence medida)
        AA = std::clamp(1.0 - AUF_A * vA / lastT, 0.0, 1.0);
        gr0A = grPrev; mFA = mSA = 1.0;
        inRelA = true;
      }
      // rama lenta: se alimenta del target suave incluso entre picos
      if (Tpk > vA) vA += (Tpk - vA) * (1.0 - std::exp(-dt / AUF_CHS));
      return AUF_WF * uA + AUF_WS * vA;
    }
    // modo release: GR = GR0·(A·e^-t/tauF + (1-A)·e^-t/tauS)
    mFA *= std::exp(-dt / TAU_AF);
    mSA *= std::exp(-dt / TAU_AS);
    double gr = gr0A * (AA * mFA + (1.0 - AA) * mSA);
    // re-entrada: si el target instantáneo supera el nodo rápido implícito en
    // la GR actual (con la rama lenta ya decayendo), el condensador recarga
    double uEff = std::max(0.0, (gr - AUF_WS * vA * mSA) / AUF_WF);
    if (!bypass && T > uEff) {
      vA *= mSA;
      uA = uEff;
      inRelA = false; relCnt = 0;
    }
    return gr;
  }

  // VCA + 2º armónico (transferencia asimétrica) proporcional a la GR.
  // y² (no y|y|, que es par-impar y daría H3): H2/H1 = VH2·(gr/20)·a/2
  inline double vcaSample(double x, double gainLin, double grDb) {
    double y = x * gainLin;
    if (grDb > 0.01) y += VCA_H2 * (grDb / 20.0) * y * y;
    return y;
  }

  inline void updateMeter(double gr) {
    double dt = 1.0 / fs;
    // Balistica VU real (IEC 60268-17): el promedio electrico full-wave llega al
    // 99% de la lectura en 300 ms -> polo de tau ~= 65 ms (4.6*tau=300). Antes
    // usabamos 300 ms de tau, ~5x mas lento que el spec (de ahi la sensacion de
    // aguja "pegajosa").
    meter += (gr - meter) * (1.0 - std::exp(-dt / 65e-3));
    // Aguja: oscilador de 2º orden. Movimientos reales (Simpson 2209, tablas
    // Ampex): resonancia ~1.1 Hz, amortiguamiento casi critico; el spec pide
    // sobrecurso 1-1.5% -> zeta=0.8 (e^(-pi*z/sqrt(1-z^2)) = 1.5%). Caida
    // simetrica a la subida (es mecanica, no tiene asimetria).
    double fn = 1.1, z = 0.8, w0 = 2 * M_PI * fn;
    ndlV += (w0 * w0 * (meter - ndlX) - 2 * z * w0 * ndlV) * dt;
    ndlX += ndlV * dt;
  }

  // proceso de un frame estéreo (ruta no-OS)
  // CV con el filtro HF del nodo (solo para la ganancia; la aguja ve la cruda)
  inline double cvSmooth(double gr) {
    grSm += (gr - grSm) * kSm;
    return grSm;
  }

  inline void processOne(double &L, double &R, double gr) {
    double grg = cvSmooth(gr);
    double gainDb = mkDb - grg;
    double g = std::pow(10.0, gainDb / 20.0);
    if (bypass) g = 1.0;   // IN apagado = bypass puro (el make-up NO se aplica:
                           // A/B con niveles iguales; ver README)
    // rampa de ganancia ~2 ms: evita clics al conmutar IN con GR/make-up altos
    gSle += (g - gSle) * kSle;
    double gs = gSle;
    L = vcaSample(L, gs, bypass ? 0 : grg);
    R = vcaSample(R, gs, bypass ? 0 : grg);
  }

  void process(double *const *ins, double *const *outs, int nFrames) {
    const double *inL = ins[0], *inR = ins[1];
    double *outL = outs[0], *outR = outs[1];
    // Dip anti-click al conmutar OS, AVANZADO POR MUESTRA (el bug original
    // avanzaba por bloque: con blocks de 512-1024 el "dip" duraba cientos de
    // ms). Bajada cos (1->0) mientras se PRE-CALIENTA el FIR del camino OS
    // (asi entra "caliente" y no hay segundo hueco), retencion a 0 y subida.
    // Total ~152 muestras (~3 ms); silencio pleno ~24 (~0.5 ms).
    const double dtc = M_PI;  // fase por muestra en las rampas cos
    for (int i = 0; i < nFrames; ++i) {
      double env;
      if (osState != os && fph == 0) { fph = 1; fc = 0; }
      if (fph == 0) env = 1.0;
      else if (fph == 1) {
        fc++; env = 0.5 + 0.5 * std::cos(dtc * fc / FLEN);        // 1 -> 0
        if (fc >= FLEN) {
          fph = os ? 3 : 2;   // OFF sin retencion: bajada + subida simetricas
          if (!os) { osState = false; osL.reset(); osR.reset(); }
          fc = 0;
        }
      } else if (fph == 3) {
        env = 0; fc++;
        if (fc >= WARM) { osState = true; fph = 2; fc = 0; }
      } else {
        fc++; env = 0.5 + 0.5 * std::cos(M_PI + dtc * fc / FLEN); // 0 -> 1
        if (fc >= FLEN) { fph = 0; fc = 0; }
      }
      curEnv = env;
      const bool audibleOs = osState;                // camino audible ahora
      // alimentar el FIR x4 de forma CONTINUA durante toda la transicion a OS
      // (bajada y retencion): si se corta, el hueco viaja por el filtro y sale
      // como un clic al final de la subida
      const bool warmOs = (os && !osState && (fph == 1 || fph == 3));
      double L = inL[i], R = inR[i];
      double gr = updateDetector(L, R);
      double grg = cvSmooth(gr);
      double gainDb = bypass ? 0.0 : mkDb - grg;     // bypass puro: sin make-up
      double g = std::pow(10.0, gainDb / 20.0);
      gSle += (g - gSle) * kSle; g = gSle;           // rampa ~2 ms (IN, OS)
      double h2 = (!bypass && grg > 0.01) ? VCA_H2 * (grg / 20.0) : 0.0;
      auto shp = [g, h2](double x) { double y = x * g; if (h2) y += h2 * y * y; return y; };
      double ol, or_;
      if (audibleOs) {
        ol = osL.run(L, shp); or_ = osR.run(R, shp);
      } else {
        ol = vcaSample(L, g, bypass ? 0 : grg);
        or_ = vcaSample(R, g, bypass ? 0 : grg);
        if (warmOs) { osL.run(L, shp); osR.run(R, shp); }  // pre-calienta sin sonar
      }
      outL[i] = ol * env; outR[i] = or_ * env;
      updateMeter(bypass ? 0.0 : gr);
    }
  }
};
