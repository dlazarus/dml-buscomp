#pragma once

// Version del plugin: unica fuente (descriptor CLAP + esquina inf. der. del frontal).
#define DML_VERSION "0.1.0"

// Geometría del frontal (unidades lógicas). Ventana final 408x819 — el MISMO
// tamaño que el Neve 1073 (WIN_W/WIN_H idénticos), con escala 1.275.
// Reproducción vectorial del panel del SSL 500 G-Comp (docs/ref/gcomp-front.png)
// con las etiquetas de la serie 4000 E (ratio 2/4/10, release .1/.3/.6/1.2/AUTO).
static const double UI_SCALE = 1.275;
static const int UI_W = 320;
static const int UI_H = 642;
static const int WIN_W = 408;              // igual que el Neve 1073
static const int WIN_H = 819;

// ---- panel ----------------------------------------------------------------
static const double PANEL_RAD = 10.0;

// ---- título ---------------------------------------------------------------
static const double TITLE_Y = 26;           // "DML   BUS-COMP"

// ---- medidor VU ------------------------------------------------------------
static const double VU_BX = 56, VU_BY = 44, VU_BW = 208, VU_BH = 152;  // bisel
static const double VU_FX = 67, VU_FY = 54, VU_FW = 186, VU_FH = 130;  // cara
static const double VCX = 160, VCY = 176;   // pivote de la aguja
static const double VRAD = 118;             // radio de la escala
static const double VU_ANG = 42;            // semiamplitud 0..20 dB (grados)
static const double VU_MAX = 20.0;          // fondo de escala
static const double VU_TICKS[6] = {0, 4, 8, 12, 16, 20};
static const double VU_SCREW_Y = 214;       // tornillo decorativo bajo la caja

// ---- botón IN --------------------------------------------------------------
static const double IN_X = 246, IN_Y = 244, IN_W = 50, IN_H = 27;

// ---- knobs (2 columnas, paso de fila 118) ----------------------------------
struct KnobUI {
  int param;
  double cx, cy, r;
  const char *label;
  int steps;             // -1 = continuo (puntero +-135 deg)
  const char *ticks[6];  // textos de detentes (los continuos usan lo/hi)
  const char *lo, *hi;
  const char *unit;      // campo informativo (no se dibuja)
};
static const double K1X = 108, K2X = 212;
static const double ROW1_Y = 296, ROW2_Y = 414, ROW3_Y = 532;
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
// "DML" del titulo es el LED/toggle del oversampling x4 (estilo Neve 1073)
// 2-dic: renombrado APOLO -> DML; al ser 3 letras (antes 5) el centro se desplaza
// a la derecha para que el conjunto «DML BUS-COMP» quede centrado en el rack.
static const double LOGO_X = 100, LOGO_Y = TITLE_Y;  // centro del texto "DML"
static const double MODEL_X = 192;                   // centro del texto "BUS-COMP"
static const double LOGO_HW = 24, LOGO_HH = 12;      // semi-caja util (area de clic del LED)
static const double FOOT_Y = 612;            // "STEREO BUS COMPRESSOR" centrado
