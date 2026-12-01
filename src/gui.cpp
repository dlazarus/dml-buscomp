// ---------------------------------------------------------------------------
// GUI de "DML BUS-COMP": frontal vectorial Cairo del SSL 500 G-Comp (estilo)
// con etiquetas serie 4000 E + ventana X11 (reparent, probado en REAPER con el
// Neve 1073). Sin texturas: degradados y trazos puros; colores tomados de
// docs/ref/gcomp-front.png.
// ---------------------------------------------------------------------------
#include "gui.h"
#include "layout.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <poll.h>
#include <string>
#include <thread>

#define EXPORT __attribute__((visibility("default")))

namespace {

void polar(double cx, double cy, double d, double angDeg, double *x, double *y) {
  double a = angDeg * M_PI / 180.0;
  *x = cx + d * std::sin(a);
  *y = cy - d * std::cos(a);
}

void txt(cairo_t *cr, double x, double y, const char *s, double size,
         bool center = true, double r = 1, double g = 1, double b = 1) {
  cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, size);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, s, &ext);
  double tx = center ? x - (ext.x_bearing + ext.width / 2.0) : x - ext.x_bearing;
  double ty = center ? y - (ext.y_bearing + ext.height / 2.0) : y - ext.y_bearing;
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, tx, ty);
  cairo_show_text(cr, s);
}

void roundRect(cairo_t *cr, double x, double y, double w, double h, double rad) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - rad, y + rad, rad, -M_PI / 2, 0);
  cairo_arc(cr, x + w - rad, y + h - rad, rad, 0, M_PI / 2);
  cairo_arc(cr, x + rad, y + h - rad, rad, M_PI / 2, M_PI);
  cairo_arc(cr, x + rad, y + rad, rad, M_PI, 3 * M_PI / 2);
  cairo_close_path(cr);
}

// ángulo del puntero: continuos -135..+135 segun valor; stepped por detente
double knobAngle(const KnobUI &k, double v) {
  if (k.steps < 0) {
    const ParamDef &d = PARAM_DEFS[k.param];
    double t = (v - d.min) / (d.max - d.min);
    return -135 + 270 * t;
  }
  int i = (int)(v + 0.5);
  if (i < 0) i = 0;
  if (i > k.steps - 1) i = k.steps - 1;
  return -135 + 270.0 * i / (k.steps - 1);
}

void drawScrew(cairo_t *cr, double x, double y, double r) {
  cairo_set_source_rgb(cr, 0.10, 0.10, 0.11);
  cairo_arc(cr, x, y, r, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, 0.22, 0.22, 0.24);
  cairo_arc(cr, x, y, r * 0.72, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.4);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.06);
  double a = 0.6;
  cairo_move_to(cr, x - r * 0.55 * std::cos(a), y - r * 0.55 * std::sin(a));
  cairo_line_to(cr, x + r * 0.55 * std::cos(a), y + r * 0.55 * std::sin(a));
  cairo_stroke(cr);
}

// ---- texturas (capas A/B; ver dml_buscomp_set_texfx) ------------------------
// Con g_tex=0 el panel es el vectorial plano actual; con g_tex=1 se añaden:
//  1) chapa con veta "hairline" + viñeta de luz desde arriba-izquierda
//  2) bisel del VU con filo superior claro e inferior oscuro (fresado)
//  3) reflejo del cristal del reloj (por encima de la aguja)
//  4) sombra proyectada bajo cada knob
static int g_tex = 0;
extern "C" EXPORT void dml_buscomp_set_texfx(int on) { g_tex = on ? 1 : 0; }

static void texPanel(cairo_t *cr) {
  // veta horizontal sutil (cepillado): lineas de alfa infimo, LCG con semilla fija
  roundRect(cr, 0, 0, UI_W, UI_H, PANEL_RAD);
  cairo_clip(cr);
  unsigned st = 0x5EED1073u;
  auto rndf = [&st]() { st = st * 1664525u + 1013904223u; return (double)(st >> 8) / 16777216.0; };
  cairo_set_line_width(cr, 0.7);
  for (double y = 2; y < UI_H; y += 1.7 + rndf() * 2.6) {
    double a = 0.006 + rndf() * 0.010;
    double c = rndf() < 0.62 ? 1.0 : 0.0;
    cairo_set_source_rgba(cr, c, c, c, a);
    cairo_move_to(cr, 0, y); cairo_line_to(cr, UI_W, y); cairo_stroke(cr);
  }
  // viñeta diagonal (luz arriba-izq, sombra abajo-der)
  cairo_pattern_t *vg = cairo_pattern_create_linear(0, 0, UI_W * 0.55, UI_H);
  cairo_pattern_add_color_stop_rgba(vg, 0.0, 1, 1, 1, 0.035);
  cairo_pattern_add_color_stop_rgba(vg, 0.45, 1, 1, 1, 0.0);
  cairo_pattern_add_color_stop_rgba(vg, 1.0, 0, 0, 0, 0.06);
  cairo_set_source(cr, vg);
  cairo_rectangle(cr, 0, 0, UI_W, UI_H);
  cairo_fill(cr);
  cairo_pattern_destroy(vg);
  cairo_reset_clip(cr);
}

static void texBevel(cairo_t *cr) {
  // filo del bisel: luz arriba, sombra abajo; y rebaje interior de la cara
  cairo_set_line_width(cr, 1.0);
  cairo_move_to(cr, VU_BX + 5, VU_BY + 0.5);
  cairo_line_to(cr, VU_BX + VU_BW - 5, VU_BY + 0.5);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.30); cairo_stroke(cr);
  cairo_move_to(cr, VU_BX + 5, VU_BY + VU_BH - 0.5);
  cairo_line_to(cr, VU_BX + VU_BW - 5, VU_BY + VU_BH - 0.5);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.35); cairo_stroke(cr);
  // sombra interior bajo el borde superior de la cara (el cristal enmarca)
  cairo_set_line_width(cr, 1.6);
  cairo_move_to(cr, VU_FX + 3, VU_FY + 0.8);
  cairo_line_to(cr, VU_FX + VU_FW - 3, VU_FY + 0.8);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.45); cairo_stroke(cr);
}

static void texGlass(cairo_t *cr) {
  // reflejo del cristal: dos franjas diagonales sobre la cara (encima de la aguja)
  roundRect(cr, VU_FX, VU_FY, VU_FW, VU_FH, 3);
  cairo_clip(cr);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.055);
  cairo_move_to(cr, VU_FX + 8, VU_FY + VU_FH * 0.60);
  cairo_line_to(cr, VU_FX + VU_FW * 0.42, VU_FY - 2);
  cairo_line_to(cr, VU_FX + VU_FW * 0.62, VU_FY - 2);
  cairo_line_to(cr, VU_FX + VU_FW * 0.20, VU_FY + VU_FH * 0.75);
  cairo_close_path(cr); cairo_fill(cr);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.035);
  cairo_move_to(cr, VU_FX + VU_FW * 0.30, VU_FY + VU_FH * 0.95);
  cairo_line_to(cr, VU_FX + VU_FW * 0.74, VU_FY - 2);
  cairo_line_to(cr, VU_FX + VU_FW * 0.80, VU_FY - 2);
  cairo_line_to(cr, VU_FX + VU_FW * 0.40, VU_FY + VU_FH * 1.02);
  cairo_close_path(cr); cairo_fill(cr);
  cairo_reset_clip(cr);
}

static void texKnobShadow(cairo_t *cr, double cx, double cy, double r) {
  // sombra proyectada difuminada (dos capas achatadas, desplazada abajo-der)
  for (int k = 0; k < 2; ++k) {
    double o = k ? 1.2 : 2.4, rr = r + (k ? 1.5 : 3.5);
    cairo_save(cr);
    cairo_translate(cr, cx + 1.0 + k, cy + o + 2.0);
    cairo_scale(cr, 1.0, 0.62);
    cairo_arc(cr, 0, 0, rr, 0, 2 * M_PI);
    cairo_set_source_rgba(cr, 0, 0, 0, k ? 0.12 : 0.07);
    cairo_fill(cr);
    cairo_restore(cr);
  }
}

// ---- medidor VU -------------------------------------------------------------
void drawVu(cairo_t *cr, double needle) {
  // bisel metálico
  cairo_pattern_t *bez = cairo_pattern_create_linear(VU_BX, VU_BY, VU_BX, VU_BY + VU_BH);
  cairo_pattern_add_color_stop_rgb(bez, 0, 0.78, 0.79, 0.80);
  cairo_pattern_add_color_stop_rgb(bez, 0.5, 0.45, 0.46, 0.47);
  cairo_pattern_add_color_stop_rgb(bez, 1, 0.68, 0.69, 0.70);
  roundRect(cr, VU_BX, VU_BY, VU_BW, VU_BH, 5);
  cairo_set_source(cr, bez);
  cairo_fill(cr);
  cairo_pattern_destroy(bez);
  // cara negra
  roundRect(cr, VU_FX, VU_FY, VU_FW, VU_FH, 3);
  cairo_set_source_rgb(cr, 0.04, 0.04, 0.045);
  cairo_fill(cr);
  cairo_save(cr);
  roundRect(cr, VU_FX, VU_FY, VU_FW, VU_FH, 3);
  cairo_clip(cr);

  // reflejo sutil en la cara (cristal)
  cairo_pattern_t *gl = cairo_pattern_create_linear(VU_FX, VU_FY, VU_FX, VU_FY + VU_FH);
  cairo_pattern_add_color_stop_rgba(gl, 0, 1, 1, 1, 0.10);
  cairo_pattern_add_color_stop_rgba(gl, 0.35, 1, 1, 1, 0.02);
  cairo_pattern_add_color_stop_rgba(gl, 1, 1, 1, 1, 0.0);
  cairo_rectangle(cr, VU_FX, VU_FY, VU_FW, VU_FH);
  cairo_set_source(cr, gl);
  cairo_fill(cr);
  cairo_pattern_destroy(gl);

  // escala 0..20 dB: solo ticks mayores con numero (como el ref.)
  for (double m : VU_TICKS) {
    double ang = -VU_ANG + (m / VU_MAX) * 2 * VU_ANG;
    double x0, y0, x1, y1;
    polar(VCX, VCY, VRAD - 16, ang, &x0, &y0);
    polar(VCX, VCY, VRAD, ang, &x1, &y1);
    cairo_set_line_width(cr, 2.0);
    cairo_set_source_rgb(cr, 0.92, 0.92, 0.92);
    cairo_move_to(cr, x0, y0);
    cairo_line_to(cr, x1, y1);
    cairo_stroke(cr);
    double lx, ly;
    char buf[8];
    snprintf(buf, sizeof buf, "%.0f", m);
    polar(VCX, VCY, VRAD - 32, ang, &lx, &ly);
    txt(cr, lx, ly, buf, 12.5);
  }
  txt(cr, VCX, 128, "dB", 16);
  txt(cr, VCX, 148, "COMPRESSION", 11.5);

  // aguja blanca con sombra
  double ang = -VU_ANG + (needle < 0 ? 0 : (needle > VU_MAX ? VU_MAX * 1.1 : needle)) / VU_MAX * 2 * VU_ANG;
  double nx, ny;
  polar(VCX, VCY, VRAD - 12, ang, &nx, &ny);
  cairo_set_line_width(cr, 3.4);
  cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
  cairo_move_to(cr, VCX + 1.5, VCY + 1.5);
  cairo_line_to(cr, nx + 1.5, ny + 1.5);
  cairo_stroke(cr);
  cairo_set_line_width(cr, 2.0);
  cairo_set_source_rgb(cr, 0.95, 0.95, 0.95);
  cairo_move_to(cr, VCX, VCY);
  cairo_line_to(cr, nx, ny);
  cairo_stroke(cr);
  cairo_restore(cr);
  // pivote
  cairo_set_source_rgb(cr, 0.85, 0.85, 0.85);
  cairo_arc(cr, VCX, VCY - 1, 2.6, 0, 2 * M_PI);
  cairo_fill(cr);
}

// ---- knobs ------------------------------------------------------------------
void drawKnob(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy, r = k.r;
  // anillo de detentes (puntos) + textos
  int nDots = k.steps < 0 ? 16 : k.steps;
  for (int i = 0; i < nDots; ++i) {
    double ang = k.steps < 0 ? (-135 + 270.0 * i / 15)
                             : (-135 + 270.0 * i / (k.steps - 1));
    double dx, dy;
    polar(cx, cy, r + 8, ang, &dx, &dy);
    cairo_set_source_rgb(cr, 0.80, 0.80, 0.80);
    cairo_arc(cr, dx, dy, 1.6, 0, 2 * M_PI);
    cairo_fill(cr);
    if (k.steps >= 0 && k.ticks[i][0]) {
      double tx2, ty2;
      polar(cx, cy, r + 17, ang, &tx2, &ty2);
      txt(cr, tx2, ty2, k.ticks[i], 9.5);
    }
  }
  if (k.steps < 0) {
    // continuos: textos de rango y "0" arriba (THRESHOLD/MAKE UP)
    double lx, ly, hx, hy;
    polar(cx, cy, r + 18, -135, &lx, &ly);
    polar(cx, cy, r + 18, 135, &hx, &hy);
    txt(cr, lx, ly, k.lo, 10);
    txt(cr, hx, hy, k.hi, 10);
    const ParamDef &d = PARAM_DEFS[k.param];
    if (d.min < 0 && d.max > 0) {
      // "0" sobre el centro solo si el valor nominal cae cerca de arriba
      double a0 = knobAngle(k, 0);
      if (std::fabs(a0) < 30) txt(cr, cx, cy - r - 17, "0", 9.5);
      else {
        double z0x, z0y;
        polar(cx, cy, r + 18, a0, &z0x, &z0y);
        txt(cr, z0x, z0y, "0", 9.5);
      }
    }
  }
  // etiqueta y unidad
  txt(cr, cx, cy - r - 33, k.label, 11.5);
  

  // cuerpo: envolvente oscura + chapa azul acerada (color del panel de ref.)
  cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
  cairo_arc(cr, cx, cy + 2, r + 3, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_pattern_t *body = cairo_pattern_create_radial(cx - r * 0.35, cy - r * 0.45, r * 0.1,
                                                      cx, cy, r * 1.15);
  cairo_pattern_add_color_stop_rgb(body, 0, 0.56, 0.70, 0.84);
  cairo_pattern_add_color_stop_rgb(body, 0.65, 0.345, 0.514, 0.66);
  cairo_pattern_add_color_stop_rgb(body, 1, 0.17, 0.27, 0.41);
  cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
  cairo_set_source(cr, body);
  cairo_fill(cr);
  cairo_pattern_destroy(body);
  // canto cromado
  cairo_set_line_width(cr, 2.0);
  cairo_set_source_rgb(cr, 0.80, 0.82, 0.84);
  cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
  cairo_stroke(cr);
  // puntero blanco
  double ang = knobAngle(k, v);
  double px, py;
  polar(cx, cy, r - 1, ang, &px, &py);
  cairo_set_line_width(cr, 3.4);
  cairo_set_source_rgb(cr, 0.97, 0.97, 0.97);
  cairo_move_to(cr, cx, cy);
  cairo_line_to(cr, px, py);
  cairo_stroke(cr);
}

}  // namespace

// ---------------------------------------------------------------------------
// Panel completo
// ---------------------------------------------------------------------------
void paint_ui(cairo_t *cr, const double v[P_NPARAMS], double needle) {
  // aluminio oscuro con degradado vertical + viñeta
  cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, 0, UI_H);
  cairo_pattern_add_color_stop_rgb(bg, 0, 0.38, 0.39, 0.40);
  cairo_pattern_add_color_stop_rgb(bg, 0.5, 0.35, 0.36, 0.37);
  cairo_pattern_add_color_stop_rgb(bg, 1, 0.28, 0.29, 0.30);
  roundRect(cr, 0, 0, UI_W, UI_H, PANEL_RAD);
  cairo_set_source(cr, bg);
  cairo_fill(cr);
  cairo_pattern_destroy(bg);

  // filo interior claro (como el panel de referencia)
  roundRect(cr, 1.2, 1.2, UI_W - 2.4, UI_H - 2.4, PANEL_RAD - 1);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.14);
  cairo_stroke(cr);
  if (g_tex) texPanel(cr);

  // tornillos de las esquinas (superiores del rack)
  drawScrew(cr, 42, TITLE_Y, 9);
  drawScrew(cr, UI_W - 42, TITLE_Y, 9);

  // título
  // "DML" es el piloto/toggle del oversampling x4 (clic), al estilo del
  // Neve 1073: con OS activo brilla en rojo brillante con halo radial
  if (v[P_OS] > 0.5) {
    cairo_pattern_t *gl = cairo_pattern_create_radial(LOGO_X, LOGO_Y, 3,
                                                      LOGO_X, LOGO_Y, 26);
    cairo_pattern_add_color_stop_rgba(gl, 0.0, 1.0, 0.15, 0.08, 0.45);
    cairo_pattern_add_color_stop_rgba(gl, 1.0, 1.0, 0.15, 0.08, 0.0);
    cairo_set_source(cr, gl);
    cairo_rectangle(cr, LOGO_X - 30, LOGO_Y - 24, 60, 48);
    cairo_fill(cr);
    cairo_pattern_destroy(gl);
    txt(cr, LOGO_X, LOGO_Y, "DML", 17, true, 0.98, 0.16, 0.10);
  } else {
    txt(cr, LOGO_X, LOGO_Y, "DML", 17, true, 0.95, 0.95, 0.95);
  }
  txt(cr, MODEL_X, TITLE_Y, "BUS-COMP", 17, true, 0.95, 0.95, 0.95);

  // línea redonda interior que enmarca los mandos (ref.)
  roundRect(cr, 24, 40, UI_W - 48, 590, 14);
  cairo_set_line_width(cr, 1.2);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.75);
  cairo_stroke(cr);

  // VU + tornillo decorativo
  drawVu(cr, needle);
  if (g_tex) { texBevel(cr); texGlass(cr); }
  drawScrew(cr, VCX, VU_SCREW_Y, 11);

  // botón IN (blanco cuando activo, como el ref.; gris apagado en bypass)
  bool in = v[P_BYPASS] > 0.5;
  cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
  roundRect(cr, IN_X - 1.5, IN_Y - 0.5, IN_W + 3, IN_H + 3, 4);
  cairo_set_source(cr, cairo_get_source(cr));
  cairo_fill(cr);
  cairo_pattern_t *bp = cairo_pattern_create_linear(IN_X, IN_Y, IN_X, IN_Y + IN_H);
  if (in) {
    cairo_pattern_add_color_stop_rgb(bp, 0, 0.86, 0.86, 0.86);
    cairo_pattern_add_color_stop_rgb(bp, 1, 0.70, 0.70, 0.70);
  } else {
    cairo_pattern_add_color_stop_rgb(bp, 0, 0.45, 0.45, 0.46);
    cairo_pattern_add_color_stop_rgb(bp, 1, 0.30, 0.30, 0.31);
  }
  roundRect(cr, IN_X, IN_Y, IN_W, IN_H, 4);
  cairo_set_source(cr, bp);
  cairo_fill(cr);
  cairo_pattern_destroy(bp);
  txt(cr, IN_X + IN_W / 2, IN_Y + IN_H / 2 + 0.5, "IN", 13,
      true, in ? 0.08 : 0.75, in ? 0.08 : 0.75, in ? 0.10 : 0.78);

  // knobs
  for (const KnobUI &k : KNOBS) if (g_tex) texKnobShadow(cr, k.cx, k.cy, k.r);
  for (const KnobUI &k : KNOBS) drawKnob(cr, k, v[k.param]);

  // pie centrado (el indicador OS vive en el logo "DML" de arriba)
  txt(cr, UI_W / 2, FOOT_Y, "STEREO BUS COMPRESSOR", 10.5, true,
      0.85, 0.85, 0.85);

  // Version en la esquina inferior derecha: 9 px efectivos con escala 1.275.
  {
    const char *ver = "v" DML_VERSION;
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 7.0);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, ver, &ext);
    cairo_set_source_rgba(cr, 0.90, 0.90, 0.92, 0.50);
    cairo_move_to(cr, UI_W - 3.0 - ext.x_bearing - ext.width,
                  UI_H - 4.0);   // linea base: texto sin descendentes
    cairo_show_text(cr, ver);
  }
}

// ---------------------------------------------------------------------------
// Editor X11
// ---------------------------------------------------------------------------
struct Editor::Impl {
  UiSink *sink = nullptr;
  bool floating = false;
  Display *dpy = nullptr;
  int scr = 0;
  Window win = 0;
  Atom atomRedraw = 0, atomDelete = 0;
  cairo_surface_t *surf = nullptr, *buf = nullptr;
  std::atomic<bool> running{false};
  std::atomic<bool> needPaint{false};
  std::thread th;

  // estado de arrastre
  int dragKnob = -1;
  double dragStartY = 0, dragStartV = 0, dragStep = 22;
  int lastPressKnob = -1;
  unsigned long lastPressMs = 0;

  double val(int id) { return sink->value(id); }
  void setVal(int id, double v) {
    const ParamDef &d = PARAM_DEFS[id];
    if (d.stepped) {
      v = std::floor(v + 0.5);
      if (v < d.min) v = d.min;
      if (v > d.max) v = d.max;
    } else {
      if (v < d.min) v = d.min;
      if (v > d.max) v = d.max;
    }
    if (v == val(id)) return;
    sink->setValueFromGui(id, v);
  }

  unsigned long nowMs() {
    return (unsigned long)(std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count());
  }

  int hitKnob(double x, double y) {
    for (int i = 0; i < 6; ++i) {
      double dx = x - KNOBS[i].cx, dy = y - KNOBS[i].cy;
      double rr = KNOBS[i].r + 12;
      if (dx * dx + dy * dy <= rr * rr) return i;
    }
    return -1;
  }

  void paint() {
    if (!surf || !buf) return;
    double v[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) v[i] = val(i);
    double nd = sink->needle();
    XLockDisplay(dpy);
    cairo_t *cb = cairo_create(buf);
    cairo_scale(cb, UI_SCALE, UI_SCALE);
    paint_ui(cb, v, nd);
    cairo_destroy(cb);
    cairo_surface_flush(buf);
    cairo_t *cw = cairo_create(surf);
    cairo_set_source_surface(cw, buf, 0, 0);
    cairo_paint(cw);
    cairo_destroy(cw);
    cairo_surface_flush(surf);
    XFlush(dpy);
    XUnlockDisplay(dpy);
  }

  void onButton(double x, double y, int button, bool press) {
    x /= UI_SCALE;
    y /= UI_SCALE;
    if (button == 4 || button == 5) {
      if (!press) return;
      int k = hitKnob(x, y);
      if (k < 0) return;
      int pid = KNOBS[k].param;
      const ParamDef &d = PARAM_DEFS[pid];
      double dir = button == 4 ? 1.0 : -1.0;
      if (d.stepped) setVal(pid, val(pid) + dir);
      else setVal(pid, val(pid) + dir * (d.max - d.min) * 0.01);
      paint();
      return;
    }
    if (button != 1) return;
    if (press) {
      // botón IN
      if (x >= IN_X - 2 && x <= IN_X + IN_W + 2 && y >= IN_Y - 2 && y <= IN_Y + IN_H + 2) {
        setVal(P_BYPASS, val(P_BYPASS) > 0.5 ? 0 : 1);
        paint();
        return;
      }
      // toggle OS: el "DML" del titulo (LED rojo cuando activo)
      if (std::fabs(x - LOGO_X) < LOGO_HW && std::fabs(y - LOGO_Y) < LOGO_HH) {
        setVal(P_OS, val(P_OS) > 0.5 ? 0 : 1);
        paint();
        return;
      }
      int k = hitKnob(x, y);
      if (k >= 0) {
        unsigned long t = nowMs();
        if (k == lastPressKnob && t - lastPressMs < 350) {
          setVal(KNOBS[k].param, PARAM_DEFS[KNOBS[k].param].def);
          lastPressKnob = -1;
          paint();
          return;
        }
        lastPressKnob = k;
        lastPressMs = t;
        dragKnob = k;
        const ParamDef &pd = PARAM_DEFS[KNOBS[k].param];
        dragStep = pd.stepped ? 12.0 : 2.0;  // px por dB (continuo fino)
        dragStartY = y;
        dragStartV = val(KNOBS[k].param);
      }
    } else {
      dragKnob = -1;
    }
  }

  void onMotion(double x, double y) {
    x /= UI_SCALE;
    y /= UI_SCALE;
    if (dragKnob < 0) return;
    int pid = KNOBS[dragKnob].param;
    const ParamDef &d = PARAM_DEFS[pid];
    double dy = dragStartY - y;
    if (d.stepped) setVal(pid, dragStartV + std::lround(dy / dragStep));
    else setVal(pid, dragStartV + dy * 0.5);   // 2 px por dB de threshold
    needPaint = true;
  }

  void loop() {
    pollfd pf;
    pf.fd = ConnectionNumber(dpy);
    pf.events = POLLIN;
    double lastNeedle = -1e9;
    unsigned long lastPaint = 0;
    while (running.load()) {
      // 25 FPS máx para la aguja; si no se mueve y no hay eventos, duerme
      int pr = poll(&pf, 1, 40);
      (void)pr;
      XLockDisplay(dpy);
      while (XPending(dpy)) {
        XEvent ev;
        XNextEvent(dpy, &ev);
        XUnlockDisplay(dpy);
        bool repaint = false;
        switch (ev.type) {
          case Expose:
            if (ev.xexpose.window == win && ev.xexpose.count == 0) repaint = true;
            break;
          case ClientMessage:
            if (ev.xclient.window == win) {
              if ((Atom)ev.xclient.data.l[0] == atomRedraw) repaint = true;
              else if ((Atom)ev.xclient.data.l[0] == atomDelete) running = false;
            }
            break;
          case ButtonPress:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, true);
            break;
          case ButtonRelease:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, false);
            break;
          case MotionNotify:
            if (ev.xmotion.window == win) {
              while (XPending(dpy)) {
                XEvent peek;
                XPeekEvent(dpy, &peek);
                if (peek.type != MotionNotify || peek.xmotion.window != win) break;
                XNextEvent(dpy, &ev);
              }
              onMotion(ev.xmotion.x, ev.xmotion.y);
            }
            break;
          case ConfigureNotify:
            repaint = true;
            break;
          default: break;
        }
        if (repaint) paint();
        XLockDisplay(dpy);
      }
      XUnlockDisplay(dpy);
      if (needPaint) { needPaint = false; paint(); continue; }
      // animación de la aguja a ~25 FPS solo si se mueve >0.02 dB
      double nd = sink->needle();
      unsigned long t = nowMs();
      if (std::fabs(nd - lastNeedle) > 0.02 && t - lastPaint > 38) {
        paint();
        lastPaint = t;
        lastNeedle = nd;
      }
    }
  }
};

Editor *Editor::create(UiSink *sink, bool floating) {
  static std::once_flag itOnce;
  std::call_once(itOnce, [] { XInitThreads(); });

  Display *dpy = XOpenDisplay(nullptr);
  if (!dpy) return nullptr;

  Impl *im = new Impl();
  im->sink = sink;
  im->floating = floating;
  im->dpy = dpy;
  im->scr = DefaultScreen(dpy);

  im->atomRedraw = XInternAtom(dpy, "DML_REDRAW", False);
  im->atomDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);

  XSetWindowAttributes at = {};
  XColor bgc = {};
  bgc.red = 0x21 * 257; bgc.green = 0x22 * 257; bgc.blue = 0x24 * 257;
  XAllocColor(dpy, DefaultColormap(dpy, im->scr), &bgc);
  at.background_pixel = bgc.pixel;
  at.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask |
                  PointerMotionMask | StructureNotifyMask | FocusChangeMask;
  Window w = XCreateWindow(dpy, RootWindow(dpy, im->scr), 0, 0, WIN_W, WIN_H, 0,
                           DefaultDepth(dpy, im->scr), InputOutput,
                           DefaultVisual(dpy, im->scr),
                           CWBackPixel | CWEventMask, &at);
  im->win = w;

  if (floating) {
    XStoreName(dpy, w, "DML BUS-COMP");
    XSetWMProtocols(dpy, w, &im->atomDelete, 1);
  } else {
    Atom ei = XInternAtom(dpy, "_XEMBED_INFO", False);
    long info[2] = {0, 0};
    XChangeProperty(dpy, w, ei, ei, 32, PropModeReplace, (unsigned char *)info, 2);
    XSizeHints sh = {};
    sh.flags = PMinSize | PMaxSize;
    sh.min_width = sh.max_width = WIN_W;
    sh.min_height = sh.max_height = WIN_H;
    XSetWMNormalHints(dpy, w, &sh);
  }

  im->surf = cairo_xlib_surface_create(dpy, w, DefaultVisual(dpy, im->scr), WIN_W, WIN_H);
  im->buf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);

  im->running = true;
  im->th = std::thread([im] { im->loop(); });

  return new Editor(im);
}

void Editor::destroy() {
  Impl *im = impl;
  if (!im) return;
  im->running = false;
  if (im->th.joinable()) im->th.join();
  if (im->buf) cairo_surface_destroy(im->buf);
  if (im->surf) cairo_surface_destroy(im->surf);
  if (im->win) XDestroyWindow(im->dpy, im->win);
  if (im->dpy) XCloseDisplay(im->dpy);
  delete im;
  delete this;
}

bool Editor::setParent(unsigned long xid) {
  XLockDisplay(impl->dpy);
  XReparentWindow(impl->dpy, impl->win, (Window)xid, 0, 0);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
  return true;
}

void Editor::setTransient(unsigned long xid) {
  XLockDisplay(impl->dpy);
  Window w = (Window)xid;
  Atom a = XInternAtom(impl->dpy, "WM_TRANSIENT_FOR", False);
  XChangeProperty(impl->dpy, impl->win, a, XA_WINDOW, 32, PropModeReplace,
                  (unsigned char *)&w, 1);
  XUnlockDisplay(impl->dpy);
}

void Editor::show() {
  XLockDisplay(impl->dpy);
  XMapRaised(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
}

void Editor::hide() {
  XLockDisplay(impl->dpy);
  XUnmapWindow(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
}

void Editor::wake() {
  if (!impl || !impl->dpy) return;
  XLockDisplay(impl->dpy);
  XEvent ev = {};
  ev.xclient.type = ClientMessage;
  ev.xclient.window = impl->win;
  ev.xclient.message_type = impl->atomRedraw;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = (long)impl->atomRedraw;
  XSendEvent(impl->dpy, impl->win, False, 0, &ev);
  XUnlockDisplay(impl->dpy);
}

// render offscreen para el mini-host / tests
extern "C" EXPORT int dml_buscomp_render_png(const char *path, const double *v,
                                             double needle) {
  double dv[P_NPARAMS];
  if (v) memcpy(dv, v, sizeof dv);
  else for (int i = 0; i < P_NPARAMS; ++i) dv[i] = PARAM_DEFS[i].def;
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);
  cairo_t *cr = cairo_create(s);
  cairo_scale(cr, UI_SCALE, UI_SCALE);
  paint_ui(cr, dv, needle);
  int st = cairo_surface_write_to_png(s, path);
  cairo_destroy(cr);
  cairo_surface_destroy(s);
  return st == CAIRO_STATUS_SUCCESS ? 0 : 1;
}
