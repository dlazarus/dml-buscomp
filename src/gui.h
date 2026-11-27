#pragma once
#include <cairo/cairo.h>
#include "params.h"

// Interfaz mínima que el editor usa para leer/escribir parámetros.
struct UiSink {
  virtual ~UiSink() {}
  virtual double value(int id) = 0;
  virtual void setValueFromGui(int id, double v) = 0;
  virtual double needle() = 0;      // posición de la aguja VU (dB de GR)
};

// Pinta el frontal completo sobre cualquier cairo_t.
void paint_ui(cairo_t *cr, const double v[P_NPARAMS], double needle);

// Editor X11 (ventana propia reparent, como el Neve 1073: probado en REAPER).
class Editor {
public:
  static Editor *create(UiSink *sink, bool floating);
  void destroy();
  bool setParent(unsigned long xid);
  void setTransient(unsigned long xid);
  void show();
  void hide();
  void wake(); // pide repintado desde cualquier hilo
private:
  struct Impl;
  Impl *impl;
  Editor(Impl *i) : impl(i) {}
};
