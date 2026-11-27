#pragma once
// Parámetros del Apolo G-Comp (CLAP ids) — ver docs/ESPEC.md
enum ParamID {
  P_THRESHOLD = 0,  // -20..+20 dB continuo
  P_MAKEUP    = 1,  // -5..+15 dB continuo
  P_ATTACK    = 2,  // idx 0..5: .1/.3/1/3/10/30 ms
  P_RELEASE   = 3,  // idx 0..4: .1/.3/.6/1.2/AUTO
  P_RATIO     = 4,  // idx 0..2: 2/4/10
  P_HPF       = 5,  // idx 0..5: OFF/30/60/105/125/185 Hz
  P_BYPASS    = 6,  // 0=IN activo (procesando), 1=bypass
  P_OS        = 7,  // oversampling x4
  P_NPARAMS
};

static const double ATK_MS[6]   = {0.1, 0.3, 1, 3, 10, 30};
static const double REL_S[4]    = {0.1, 0.3, 0.6, 1.2};   // idx 4 = AUTO
static const double RATIO_V[3]  = {2, 4, 10};
static const double HPF_HZ[6]   = {0, 30, 60, 105, 125, 185}; // 0 = OFF
