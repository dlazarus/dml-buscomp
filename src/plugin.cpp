// ---------------------------------------------------------------------------
// DML BUS-COMP — clon del compresor de bus SSL 4000 E ("Quad") en CLAP (Linux)
// Estructura CLAP/X11 calcada del Neve 1073 (probada en REAPER 7.84).
// 2-dic: renombrado Apolo -> DML (decisión del titular): id com.dml.buscomp,
// nombre "DML BUS-COMP", vendor DML. El plugin viejo (com.apolo.gcomp) se borra.
// ---------------------------------------------------------------------------
#include <clap/entry.h>
#include <clap/plugin.h>
#include <clap/factory/plugin-factory.h>
#include <clap/host.h>
#include <clap/id.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/stream.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/gui.h>
#include <clap/ext/state.h>
#include <clap/ext/log.h>

#include "params.h"
#include "dsp.h"
#include "gui.h"
#include "layout.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <mutex>
#include <vector>

static const char *const PLUGIN_FEATURES[] = {
    CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_COMPRESSOR,
    CLAP_PLUGIN_FEATURE_STEREO, nullptr};

static const clap_plugin_descriptor_t PLUGIN_DESC = {
    CLAP_VERSION,
    "com.dml.buscomp",   // id (2-dic: antes com.apolo.gcomp; limpieza total, sin migración)
    "DML BUS-COMP",      // name (etiqueta que muestra el host: "CLAP: DML BUS-COMP (DML)")
    "DML",               // vendor
    "", "", "",
    DML_VERSION,  // version (macro en layout.h)
    "Compresor de bus estilo SSL 4000 E (Quad Compressor)",
    PLUGIN_FEATURES,
};

struct MyPlugin : UiSink {
  const clap_host_t *host = nullptr;
  const clap_host_params_t *hostParams = nullptr;
  const clap_host_log_t *hostLog = nullptr;

  std::atomic<double> values[P_NPARAMS];
  double snap[P_NPARAMS] = {};
  GCompDSP dsp;

  bool needSync = true;
  bool running = false;

  std::mutex qm;
  std::vector<std::pair<clap_id, double>> queue;

  std::vector<double> bufL, bufR;   // conversión float<->double

  Editor *editor = nullptr;

  MyPlugin() {
    for (int i = 0; i < P_NPARAMS; ++i) {
      values[i].store(PARAM_DEFS[i].def);
      snap[i] = PARAM_DEFS[i].def;
    }
  }

  void log(const char *m) {
    if (hostLog && hostLog->log) hostLog->log(host, CLAP_LOG_PLUGIN_MISBEHAVING, m);
  }

  // ---- UiSink (hilo GUI)
  double value(int id) override { return values[id].load(); }
  double needle() override {
    double n = dsp.ndlX;
    return n < 0 ? 0 : n;
  }
  void setValueFromGui(int id, double v) override {
    values[id].store(v);
    {
      std::lock_guard<std::mutex> g(qm);
      queue.push_back({(clap_id)id, v});
    }
    if (hostParams && hostParams->request_flush) hostParams->request_flush(host);
    if (editor) editor->wake();
  }

  void refreshCoeffs() {
    for (int i = 0; i < P_NPARAMS; ++i) snap[i] = values[i].load();
    dsp.thrDb = snap[P_THRESHOLD];
    dsp.refShift = dsp.NOM_REF_SHIFT;   // knob 0 = umbral -18 dBFS (0 VU nominal)
    dsp.mkDb = snap[P_MAKEUP];
    dsp.atk = (int)(snap[P_ATTACK] + 0.5);
    dsp.rel = (int)(snap[P_RELEASE] + 0.5);
    dsp.ratio = (int)(snap[P_RATIO] + 0.5);
    dsp.hpf = (int)(snap[P_HPF] + 0.5);
    dsp.bypass = snap[P_BYPASS] < 0.5;      // "IN" encendido = procesa
    dsp.os = snap[P_OS] > 0.5;
  }
};

// ---------------------------------------------------------------------------
// clap.audio-processor
// ---------------------------------------------------------------------------
static bool AP_activate(const clap_plugin_t *p, double sr, uint32_t, uint32_t) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  m->dsp.setSampleRate(sr);
  m->dsp.reset();
  m->refreshCoeffs();
  m->needSync = true;
  return true;
}
static bool AP_start(const clap_plugin_t *p) { ((MyPlugin *)p->plugin_data)->running = true; return true; }
static void AP_stop(const clap_plugin_t *p) { ((MyPlugin *)p->plugin_data)->running = false; }
static void AP_reset(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  m->dsp.reset();
  m->needSync = true;
}

static void emitQueue(const clap_output_events_t *out,
                      std::vector<std::pair<clap_id, double>> &q) {
  if (out && out->try_push) {
    for (auto &it : q) {
      clap_event_param_value_t ev = {};
      ev.header.size = sizeof ev;
      ev.header.type = CLAP_EVENT_PARAM_VALUE;
      ev.header.time = 0;
      ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
      ev.header.flags = CLAP_EVENT_IS_LIVE;
      ev.param_id = it.first;
      ev.cookie = nullptr;
      ev.note_id = -1;
      ev.port_index = -1;
      ev.channel = -1;
      ev.key = -1;
      ev.value = it.second;
      out->try_push(out, &ev.header);
    }
  }
  q.clear();
}

static clap_process_status AP_process(const clap_plugin_t *p, const clap_process_t *pr) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;

  const clap_input_events_t *in = pr->in_events;
  if (in) {
    uint32_t n = in->size(in);
    for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (!h) continue;
      if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE) {
        const clap_event_param_value_t *ev = (const clap_event_param_value_t *)h;
        if (ev->param_id < P_NPARAMS) m->values[ev->param_id].store(ev->value);
      }
    }
  }
  {
    std::lock_guard<std::mutex> g(m->qm);
    if (!m->queue.empty()) emitQueue(pr->out_events, m->queue);
  }

  bool dirty = false;
  for (int i = 0; i < P_NPARAMS; ++i)
    if (m->values[i].load() != m->snap[i]) { dirty = true; break; }
  if (dirty) m->refreshCoeffs();

  if (m->needSync) {
    if (!m->running) m->dsp.syncOS(m->dsp.os);   // estado cargado: sin dip
    m->needSync = false;
  }

  if (pr->audio_outputs_count == 0 || !pr->audio_outputs) return CLAP_PROCESS_CONTINUE;
  clap_audio_buffer_t &outB = pr->audio_outputs[0];
  uint32_t nFrames = pr->frames_count;
  if (outB.data32 == nullptr) return CLAP_PROCESS_CONTINUE;

  const float *inL = nullptr, *inR = nullptr;
  if (pr->audio_inputs_count > 0 && pr->audio_inputs && pr->audio_inputs[0].data32) {
    const clap_audio_buffer_t &inB = pr->audio_inputs[0];
    inL = inB.data32[0];
    inR = inB.channel_count > 1 ? inB.data32[1] : inB.data32[0];
  }

  if (m->bufL.size() < nFrames) { m->bufL.resize(nFrames); m->bufR.resize(nFrames); }
  double *dL = m->bufL.data(), *dR = m->bufR.data();
  for (uint32_t i = 0; i < nFrames; ++i) {
    dL[i] = inL ? inL[i] : 0.0;
    dR[i] = inR ? inR[i] : 0.0;
  }
  double *ins[2] = {dL, dR};
  double *outs[2] = {dL, dR};      // in-place sobre el buffer temporal
  m->dsp.process(ins, outs, (int)nFrames);
  float *oL = outB.data32[0], *oR = outB.channel_count > 1 ? outB.data32[1] : outB.data32[0];
  for (uint32_t i = 0; i < nFrames; ++i) {
    oL[i] = (float)dL[i];
    if (oR) oR[i] = (float)dR[i];
  }
  return CLAP_PROCESS_CONTINUE;
}

// ---------------------------------------------------------------------------
// clap.audio-ports
// ---------------------------------------------------------------------------
static uint32_t AP_num(const clap_plugin_t *, bool) { return 1; }
static bool AP_portInfo(const clap_plugin_t *, uint32_t index, bool,
                        clap_audio_port_info_t *info) {
  if (index > 0 || !info) return false;
  memset(info, 0, sizeof *info);
  info->id = 0;
  snprintf(info->name, sizeof info->name, "Stereo");
  info->flags = CLAP_AUDIO_PORT_IS_MAIN;
  info->channel_count = 2;
  info->port_type = nullptr;
  info->in_place_pair = CLAP_INVALID_ID;
  return true;
}
static const clap_plugin_audio_ports_t AUDIO_PORTS = {AP_num, AP_portInfo};

// ---------------------------------------------------------------------------
// clap.params
// ---------------------------------------------------------------------------
static uint32_t PR_count(const clap_plugin_t *) { return P_NPARAMS; }

static bool PR_getInfo(const clap_plugin_t *, uint32_t index, clap_param_info_t *info) {
  if (index >= P_NPARAMS || !info) return false;
  memset(info, 0, sizeof *info);
  info->id = index;
  info->flags = CLAP_PARAM_IS_AUTOMATABLE;
  if (PARAM_DEFS[index].stepped) info->flags |= CLAP_PARAM_IS_STEPPED;
  snprintf(info->name, sizeof info->name, "%s", PARAM_DEFS[index].name);
  info->min_value = PARAM_DEFS[index].min;
  info->max_value = PARAM_DEFS[index].max;
  info->default_value = PARAM_DEFS[index].def;
  return true;
}

static bool PR_getValue(const clap_plugin_t *p, clap_id id, double *out) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (id >= P_NPARAMS || !out) return false;
  *out = m->values[id].load();
  return true;
}

static bool PR_valueToText(const clap_plugin_t *, clap_id id, double v, char *buf, uint32_t cap) {
  if (id >= P_NPARAMS || !buf || cap == 0) return false;
  switch (id) {
    case P_THRESHOLD: snprintf(buf, cap, "%+.1f dB", v); break;
    case P_MAKEUP:    snprintf(buf, cap, "%+.1f dB", v); break;
    case P_ATTACK:    snprintf(buf, cap, "%g ms", ATK_MS[(int)v]); break;
    case P_RELEASE:   if ((int)v >= 4) snprintf(buf, cap, "AUTO");
                      else snprintf(buf, cap, "%g s", REL_S[(int)v]); break;
    case P_RATIO:     snprintf(buf, cap, "%.0f : 1", RATIO_V[(int)v]); break;
    case P_HPF:       if ((int)v <= 0) snprintf(buf, cap, "OFF");
                      else snprintf(buf, cap, "%.0f Hz", HPF_HZ[(int)v]); break;
    case P_BYPASS:    snprintf(buf, cap, "%s", v > 0.5 ? "In" : "Out"); break;
    case P_OS:        snprintf(buf, cap, "%s", v > 0.5 ? "OS x4 On" : "OS x4 Off"); break;
    default: return false;
  }
  return true;
}

static bool PR_textToValue(const clap_plugin_t *, clap_id id, const char *text, double *out) {
  if (id >= P_NPARAMS || !text || !out) return false;
  if (id == P_BYPASS || id == P_OS) {
    if (!strcasecmp(text, "on") || !strcasecmp(text, "in") || !strcmp(text, "1")) { *out = 1; return true; }
    if (!strcasecmp(text, "off") || !strcasecmp(text, "out") || !strcmp(text, "0")) { *out = 0; return true; }
  }
  if (id == P_RELEASE && !strcasecmp(text, "auto")) { *out = 4; return true; }
  if (id == P_HPF && (!strcasecmp(text, "off") || !strcasecmp(text, "none"))) { *out = 0; return true; }
  double v;
  if (sscanf(text, "%lf", &v) != 1) return false;
  const ParamDef &d = PARAM_DEFS[id];
  if (v < d.min || v > d.max) return false;
  *out = v;
  return true;
}

static void PR_flush(const clap_plugin_t *p, const clap_input_events_t *,
                     const clap_output_events_t *out) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  std::lock_guard<std::mutex> g(m->qm);
  emitQueue(out, m->queue);
  if (m->editor) m->editor->wake();
}

static const clap_plugin_params_t PARAMS = {
  PR_count, PR_getInfo, PR_getValue, PR_valueToText, PR_textToValue, PR_flush,
};

// ---------------------------------------------------------------------------
// clap.state ("gcomp1 <v0..v7>")
// ---------------------------------------------------------------------------
static bool ST_save(const clap_plugin_t *p, const clap_ostream_t *st) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  char buf[256];
  int n = snprintf(buf, sizeof buf, "gcomp1");
  for (int i = 0; i < P_NPARAMS && n < (int)sizeof buf - 20; ++i)
    n += snprintf(buf + n, sizeof buf - n, " %.9g", m->values[i].load());
  n += snprintf(buf + n, sizeof buf - n, "\n");
  return st->write(st, buf, n) == n;
}
static bool ST_load(const clap_plugin_t *p, const clap_istream_t *st) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  char buf[512];
  size_t off = 0;
  while (off < sizeof buf - 1) {
    int64_t r = st->read(st, buf + off, sizeof buf - 1 - off);
    if (r <= 0) break;
    off += (size_t)r;
  }
  buf[off] = 0;
  if (strncmp(buf, "gcomp1", 6) != 0) return false;
  double v[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) v[i] = PARAM_DEFS[i].def;
  const char *s = buf + 6;
  int got = 0;
  while (got < P_NPARAMS) {
    while (*s == ' ' || *s == '\t') s++;
    if (!*s || *s == '\n') break;
    char *end;
    double d = strtod(s, &end);
    if (end == s) break;
    v[got++] = d;
    s = end;
  }
  if (got < 6) return false;
  for (int i = 0; i < P_NPARAMS; ++i) {
    m->values[i].store(v[i]);
    m->snap[i] = v[i];
  }
  m->refreshCoeffs();
  m->dsp.reset();
  m->needSync = true;
  if (m->editor) m->editor->wake();
  return true;
}
static const clap_plugin_state_t STATE = {ST_save, ST_load};

// ---------------------------------------------------------------------------
// clap.gui (x11)
// ---------------------------------------------------------------------------
static bool G_isApi(const clap_plugin_t *, const char *api, bool) {
  return api && !strcmp(api, CLAP_WINDOW_API_X11);
}
static bool G_pref(const clap_plugin_t *, const char **api, bool *floating) {
  *api = CLAP_WINDOW_API_X11;
  *floating = false;
  return true;
}
static bool G_create(const clap_plugin_t *p, const char *api, bool floating) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!api || strcmp(api, CLAP_WINDOW_API_X11) != 0) return false;
  if (m->editor) return false;
  m->editor = Editor::create(m, floating);
  if (!m->editor) {
    m->log("DML BUS-COMP: no se pudo abrir la conexion X11");
    return false;
  }
  return true;
}
static void G_destroy(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) { m->editor->destroy(); m->editor = nullptr; }
}
static bool G_getSize(const clap_plugin_t *, uint32_t *w, uint32_t *h) {
  *w = WIN_W; *h = WIN_H;
  return true;
}
static bool G_setParent(const clap_plugin_t *p, const clap_window_t *win) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor || !win || strcmp(win->api, CLAP_WINDOW_API_X11) != 0) return false;
  return m->editor->setParent((unsigned long)win->x11);
}
static bool G_setTransient(const clap_plugin_t *p, const clap_window_t *win) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor || !win || strcmp(win->api, CLAP_WINDOW_API_X11) != 0) return false;
  m->editor->setTransient((unsigned long)win->x11);
  return true;
}
static bool G_show(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor) return false;
  m->editor->show();
  return true;
}
static bool G_hide(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor) return false;
  m->editor->hide();
  return true;
}
static const clap_plugin_gui_t GUI = {
  G_isApi, G_pref, G_create, G_destroy, nullptr, G_getSize, nullptr, nullptr,
  nullptr, nullptr, G_setParent, G_setTransient, nullptr, G_show, G_hide,
};

// ---------------------------------------------------------------------------
// clap_plugin
// ---------------------------------------------------------------------------
static bool PL_init(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->host && m->host->get_extension) {
    m->hostParams = (const clap_host_params_t *)m->host->get_extension(m->host, CLAP_EXT_PARAMS);
    m->hostLog = (const clap_host_log_t *)m->host->get_extension(m->host, CLAP_EXT_LOG);
  }
  return true;
}
static void PL_destroy(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) { m->editor->destroy(); m->editor = nullptr; }
  delete m;
}
static void PL_deactivate(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) m->editor->wake();
}
static void PL_onMainThread(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) m->editor->wake();
}
static const void *PL_getExt(const clap_plugin_t *, const char *id) {
  if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &AUDIO_PORTS;
  if (!strcmp(id, CLAP_EXT_PARAMS)) return &PARAMS;
  if (!strcmp(id, CLAP_EXT_STATE)) return &STATE;
  if (!strcmp(id, CLAP_EXT_GUI)) return &GUI;
  return nullptr;
}

static const clap_plugin_t PLUGIN = {
  &PLUGIN_DESC, nullptr, PL_init, PL_destroy, AP_activate, PL_deactivate,
  AP_start, AP_stop, AP_reset, AP_process, PL_getExt, PL_onMainThread,
};

// ---------------------------------------------------------------------------
// factory + entry
// ---------------------------------------------------------------------------
static uint32_t F_count(const clap_plugin_factory_t *) { return 1; }
static const clap_plugin_descriptor_t *F_desc(const clap_plugin_factory_t *, uint32_t i) {
  return i == 0 ? &PLUGIN_DESC : nullptr;
}
static const clap_plugin_t *F_create(const clap_plugin_factory_t *, const clap_host_t *host,
                                     const char *pluginId) {
  if (strcmp(pluginId, PLUGIN_DESC.id) != 0) return nullptr;
  MyPlugin *m = new MyPlugin();
  m->host = host;
  clap_plugin_t *p = new clap_plugin_t(PLUGIN);
  p->plugin_data = m;
  return p;
}
static const clap_plugin_factory_t FACTORY = {F_count, F_desc, F_create};

static bool E_init(const char *) { return true; }
static void E_deinit() {}
static const void *E_getFactory(const char *id) {
  return !strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &FACTORY : nullptr;
}

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION, E_init, E_deinit, E_getFactory,
};
