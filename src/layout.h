#pragma once
// Geometría del frontal (unidades lógicas; UI_SCALE=2 para ventana nítida).
// Reproducción vectorial del panel del SSL 500 G-Comp (docs/ref/gcomp-front.png)
// con las etiquetas de la serie 4000 E (ratio 2/4/10, release .1/.3/.6/1.2/AUTO).
static const int UI_SCALE = 2;
static const int UI_W = 340;
static const int UI_H = 560;
static const int WIN_W = UI_W * UI_SCALE;   // 680
static const int WIN_H = UI_H * UI_SCALE;   // 1120

// ---- panel ----------------------------------------------------------------
static const double PANEL_RAD = 10.0;

// ---- título ---------------------------------------------------------------
static const double TITLE_Y = 28;           // "APOLO   G-COMP"

// ---- medidor VU ------------------------------------------------------------
static const double VU_BX = 62, VU_BY = 48, VU_BW = 216, VU_BH = 124;  // bisel
static const double VU_FX = 74, VU_FY = 58, VU_FW = 192, VU_FH = 100;  // cara
static const double VCX = 170, VCY = 156;   // pivote de la aguja
static const double VRAD = 94;              // radio de la escala
static const double VU_ANG = 42;            // semiamplitud 0..20 dB (grados)
static const double VU_MAX = 20.0;          // fondo de escala
static const double VU_TICKS[6] = {0, 4, 8, 12, 16, 20};
static const double VU_SCREW_Y = 200;       // tornillo decorativo bajo la caja

// ---- botón IN --------------------------------------------------------------
static const double IN_X = 264, IN_Y = 240, IN_W = 54, IN_H = 28;

// ---- knobs (2 columnas, paso de fila 104) ----------------------------------
struct KnobUI {
  int param;
  double cx, cy, r;
  const char *label;
  int steps;             // -1 = continuo (puntero +-135 deg)
  const char *ticks[6];  // textos de detentes
  const char *lo, *hi;   // textos de rango para continuos
  const char *unit;      // ms / s / Hz / dB
};
static const double K1X = 118, K2X = 224;
static const double ROW1_Y = 272, ROW2_Y = 376, ROW3_Y = 480;
static const KnobUI KNOBS[6] = {
  { P_THRESHOLD, K1X, ROW1_Y, 20, "THRESHOLD", -1,
    {"", "", "", "", "", ""}, "-20", "+20", "dB" },
  { P_MAKEUP,    K2X, ROW1_Y, 20, "MAKE UP",   -1,
    {"", "", "", "", "", ""}, "-",  "+",   "dB" },
  { P_ATTACK,    K1X, ROW2_Y, 20, "ATTACK",     6,
    {".1", ".3", "1", "3", "10", "30"}, "", "", "ms" },
  { P_RELEASE,   K2X, ROW2_Y, 20, "RELEASE",    5,
    {".1", ".3", ".6", "1.2", "AUTO", ""}, "", "", "s" },
  { P_RATIO,     K1X, ROW3_Y, 20, "RATIO",      3,
    {"2", "4", "10", "", "", ""}, "", "", "" },
  { P_HPF,       K2X, ROW3_Y, 18, "HPF",        6,
    {"OFF", "30", "60", "105", "125", "185"}, "", "", "Hz" },
};

// ---- extras ----------------------------------------------------------------
static const double OS_X = 44, OS_Y = 540;   // toggle OS x4 (extra)
static const double FOOT_Y = 540;            // "STEREO BUS COMPRESSOR"
