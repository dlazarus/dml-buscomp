#pragma once
// Geometría del frontal (unidades lógicas; UI_SCALE=2 para ventana nítida).
// Reproducción vectorial del panel del SSL 500 G-Comp (docs/ref/gcomp-front.png)
// con las etiquetas de la serie 4000 E (ratio 2/4/10, release .1/.3/.6/1.2/AUTO).
// Ventana final: 640x900 (cabe en 1080p con la ventana de REAPER).
static const int UI_SCALE = 2;
static const int UI_W = 320;
static const int UI_H = 450;
static const int WIN_W = UI_W * UI_SCALE;   // 640
static const int WIN_H = UI_H * UI_SCALE;   // 900

// ---- panel ----------------------------------------------------------------
static const double PANEL_RAD = 10.0;

// ---- título ---------------------------------------------------------------
static const double TITLE_Y = 24;           // "APOLO   G-COMP"

// ---- medidor VU ------------------------------------------------------------
static const double VU_BX = 56, VU_BY = 40, VU_BW = 208, VU_BH = 112;  // bisel
static const double VU_FX = 67, VU_FY = 49, VU_FW = 186, VU_FH = 90;   // cara
static const double VCX = 160, VCY = 138;   // pivote de la aguja
static const double VRAD = 86;              // radio de la escala
static const double VU_ANG = 42;            // semiamplitud 0..20 dB (grados)
static const double VU_MAX = 20.0;          // fondo de escala
static const double VU_TICKS[6] = {0, 4, 8, 12, 16, 20};
static const double VU_SCREW_Y = 166;       // tornillo decorativo bajo la caja

// ---- botón IN --------------------------------------------------------------
static const double IN_X = 248, IN_Y = 186, IN_W = 48, IN_H = 26;

// ---- knobs (2 columnas, paso de fila 76) -----------------------------------
struct KnobUI {
  int param;
  double cx, cy, r;
  const char *label;
  int steps;             // -1 = continuo (puntero +-135 deg)
  const char *ticks[6];  // textos de detentes (los continuos usan lo/hi)
  const char *lo, *hi;
  const char *unit;      // no se dibuja (el panel aprieta); campo informativo
};
static const double K1X = 110, K2X = 210;
static const double ROW1_Y = 236, ROW2_Y = 312, ROW3_Y = 388;
static const KnobUI KNOBS[6] = {
  { P_THRESHOLD, K1X, ROW1_Y, 17, "THRESHOLD", -1,
    {"", "", "", "", "", ""}, "-20", "+20", "dB" },
  { P_MAKEUP,    K2X, ROW1_Y, 17, "MAKE UP",   -1,
    {"", "", "", "", "", ""}, "-",  "+",   "dB" },
  { P_ATTACK,    K1X, ROW2_Y, 17, "ATTACK",     6,
    {".1", ".3", "1", "3", "10", "30"}, "", "", "ms" },
  { P_RELEASE,   K2X, ROW2_Y, 17, "RELEASE",    5,
    {".1", ".3", ".6", "1.2", "AUTO", ""}, "", "", "s" },
  { P_RATIO,     K1X, ROW3_Y, 17, "RATIO",      3,
    {"2", "4", "10", "", "", ""}, "", "", "" },
  { P_HPF,       K2X, ROW3_Y, 15, "HPF",        6,
    {"OFF", "30", "60", "105", "125", "185"}, "", "", "Hz" },
};

// ---- extras ----------------------------------------------------------------
static const double OS_X = 42, OS_Y = 438;   // toggle OS x4 (extra)
static const double FOOT_Y = 438;            // "STEREO BUS COMPRESSOR"
