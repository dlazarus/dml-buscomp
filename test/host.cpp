// Mini-host CLAP de pruebas para el Apolo G-Comp: carga el .clap, ejercita
// params/state/proceso y renderiza la GUI a PNG.
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>

#include <clap/entry.h>
#include <clap/host.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/process.h>
#include <clap/stream.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/gui.h>
#include <clap/ext/state.h>

static int g_fail = 0;
#define CHECK(cond, msg)                                            \
  do {                                                              \
    if (cond) printf("  ok   : %s\n", msg);                         \
    else { printf("  FALLO: %s\n", msg); g_fail = 1; }              \
  } while (0)

static uint32_t zero_size(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *zero_get(const clap_input_events_t *, uint32_t) { return nullptr; }
static const clap_input_events_t EMPTYQ = {nullptr, zero_size, zero_get};

static int g_pushed = 0;
static bool out_push(const clap_output_events_t *, const clap_event_header_t *h) {
  if (h->type == CLAP_EVENT_PARAM_VALUE) g_pushed++;
  return true;
}
static const clap_output_events_t OUTQ = {nullptr, out_push};

static const void *host_getExt(const clap_host_t *, const char *) { return nullptr; }
static void host_noop(const clap_host_t *) {}
static void host_noop2(const clap_host_t *) {}
static void host_noop3(const clap_host_t *) {}
static const clap_host_t HOST = {
    CLAP_VERSION, nullptr, "clap_host_test", "Apolo", "", "0.1",
    host_getExt, host_noop, host_noop2, host_noop3,
};

struct MemOut { std::string s; };
static int64_t mo_write(const clap_ostream_t *st, const void *b, uint64_t n) {
  ((MemOut *)st->ctx)->s.append((const char *)b, n);
  return (int64_t)n;
}
struct MemIn { const char *p; size_t n, off; };
static int64_t mi_read(const clap_istream_t *st, void *b, uint64_t n) {
  MemIn *m = (MemIn *)st->ctx;
  size_t r = (m->n - m->off) < n ? (m->n - m->off) : n;
  memcpy(b, m->p + m->off, r);
  m->off += r;
  return (int64_t)r;
}

struct InQueue {
  clap_event_param_value_t evs[10];
  int n;
  static uint32_t size(const clap_input_events_t *q) { return ((InQueue *)q->ctx)->n; }
  static const clap_event_header_t *get(const clap_input_events_t *q, uint32_t i) {
    auto *self = (InQueue *)q->ctx;
    return &self->evs[i].header;
  }
};
static void fillEv(clap_event_param_value_t &e, int id, double v) {
  memset(&e, 0, sizeof e);
  e.header.size = sizeof e;
  e.header.type = CLAP_EVENT_PARAM_VALUE;
  e.header.time = 0;
  e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
  e.param_id = id;
  e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
  e.value = v;
}

static double rms(const float *p, uint32_t n) {
  double s = 0;
  for (uint32_t i = 0; i < n; ++i) s += (double)p[i] * p[i];
  return sqrt(s / n);
}
static double peak(const float *p, uint32_t n) {
  double m = 0;
  for (uint32_t i = 0; i < n; ++i) { double a = fabs(p[i]); if (a > m) m = a; }
  return m;
}
static bool finiteBuf(const float *p, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) if (!std::isfinite(p[i])) return false;
  return true;
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "ssl-bus-comp.clap";
  printf("== Apolo G-Comp :: mini-host CLAP ==\n");

  void *lib = dlopen(path, RTLD_NOW);
  if (!lib) { printf("dlopen: %s\n", dlerror()); return 1; }
  auto entry = (const clap_plugin_entry_t *)dlsym(lib, "clap_entry");
  CHECK(entry != nullptr, "simbolo clap_entry");
  if (!entry) return 1;
  CHECK(entry->init(path), "entry.init");
  auto factory = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  CHECK(factory != nullptr, "factory clap.plugin-factory");
  if (!factory) return 1;
  CHECK(factory->get_plugin_count(factory) == 1, "1 plugin en el factory");
  const clap_plugin_descriptor_t *desc = factory->get_plugin_descriptor(factory, 0);
  CHECK(desc && !strcmp(desc->id, "com.apolo.gcomp"), "descriptor com.apolo.gcomp");
  const clap_plugin_t *p = factory->create_plugin(factory, &HOST, "com.apolo.gcomp");
  CHECK(p != nullptr, "create_plugin");
  if (!p) return 1;
  CHECK(p->init(p), "plugin.init");

  auto ports = (const clap_plugin_audio_ports_t *)p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
  auto prm = (const clap_plugin_params_t *)p->get_extension(p, CLAP_EXT_PARAMS);
  auto stx = (const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE);
  auto gui = (const clap_plugin_gui_t *)p->get_extension(p, CLAP_EXT_GUI);
  CHECK(ports && prm && stx && gui, "extensiones audio-ports/params/state/gui");
  CHECK(gui && gui->is_api_supported(p, CLAP_WINDOW_API_X11, false), "gui soporta x11 embebido");

  clap_audio_port_info_t pi{};
  CHECK(ports->count(p, true) == 1 && ports->get(p, 0, true, &pi) &&
            pi.channel_count == 2 && (pi.flags & CLAP_AUDIO_PORT_IS_MAIN),
        "puerto de entrada stereo principal");
  CHECK(prm->count(p) == 8, "8 parametros");

  CHECK(p->activate(p, 44100.0, 16, 512), "activate 44.1k");
  CHECK(p->start_processing(p), "start_processing");

  const uint32_t N = 1024;
  static float inL[N], inR[N], outL[N], outR[N];
  float *inD[2] = {inL, inR};
  float *outD[2] = {outL, outR};
  clap_audio_buffer_t inB = {inD, nullptr, 2, 0, 0};
  clap_audio_buffer_t outB = {outD, nullptr, 2, 0, 0};

  // 1 kHz a -3 dBFS: con THRESHOLD 0 y RATIO 4:1 (defectos) comprime fuerte
  for (uint32_t i = 0; i < N; ++i) {
    double s = 0.707 * sin(2 * M_PI * 1000.0 * i / 44100.0);
    inL[i] = (float)s;
    inR[i] = (float)s;
  }
  auto mkProc = [&](const clap_input_events_t *in) {
    static clap_process_t pr;
    memset(&pr, 0, sizeof pr);
    pr.steady_time = 0;
    pr.frames_count = N;
    pr.audio_inputs = &inB;
    pr.audio_outputs = &outB;
    pr.audio_inputs_count = 1;
    pr.audio_outputs_count = 1;
    pr.in_events = in;
    pr.out_events = &OUTQ;
    return pr;
  };

  memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
  clap_process_t pr = mkProc(&EMPTYQ);
  CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process (default)");
  CHECK(finiteBuf(outL, N) && finiteBuf(outR, N), "salida finita (default)");

  // dejar asentar la envolvente (20 bloques) y medir
  for (int k = 0; k < 20; ++k) p->process(p, &pr);
  double i0 = rms(inL, N), o0 = rms(outL, N);
  printf("       rms in=%.4f out=%.4f (1kHz -3dBFS, thr 0, ratio 4:1)\n", i0, o0);
  CHECK(o0 < i0 * 0.63, "comprime: salida al menos -4 dB con thr 0 y senal por encima");
  CHECK(peak(outL, N) < 0.75 && peak(outL, N) > 0.1, "sin explotar ni enmudecer");

  // bypass (In=0, makeup 0): salida = entrada
  {
    InQueue iq{};
    iq.n = 1;
    fillEv(iq.evs[0], 6 /*P_BYPASS*/, 0.0);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t pr2 = mkProc(&INQ);
    memset(outL, 0, sizeof outL);
    p->process(p, &pr2);
    clap_process_t idle = mkProc(&EMPTYQ);
    for (int k = 0; k < 20; ++k) { memset(outL, 0, sizeof outL); p->process(p, &idle); }
    double ob = rms(outL, N);
    printf("       bypass: rms=%.4f (in=%.4f)\n", ob, i0);
    CHECK(fabs(ob - i0) < 0.01 * i0 + 1e-4, "IN apagado = transparencia total");
  }

  // IN apagado = bypass PURO: el make-up tampoco se aplica (A/B nivelado)
  {
    InQueue iq{};
    iq.n = 2;
    fillEv(iq.evs[0], 6, 0.0);      // bypass
    fillEv(iq.evs[1], 1 /*P_MAKEUP*/, 6.0);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t pr2 = mkProc(&INQ);
    p->process(p, &pr2);
    memset(outL, 0, sizeof outL);
    clap_process_t idleM = mkProc(&EMPTYQ);
    p->process(p, &idleM);
    double om = rms(outL, N);
    // dejar que pase la rampa anti-clic de 2 ms (~90 muestras)
    for (int k = 0; k < 4; ++k) p->process(p, &idleM);
    memset(outL, 0, sizeof outL);
    p->process(p, &idleM);
    om = rms(outL, N);
    printf("       bypass+makeup+6: rms=%.4f (in=%.4f, x%.2f)\n", om, i0, om / i0);
    CHECK(fabs(om - i0) < 0.01 * i0 + 1e-4, "bypass ignora el make-up (unidad)");
  }

  // HPF sidechain: con 60 Hz + HPF 185 la compresión cae mucho
  {
    for (uint32_t i = 0; i < N; ++i) {
      double s = 0.707 * sin(2 * M_PI * 60.0 * i / 44100.0);
      inL[i] = inR[i] = (float)s;
    }
    InQueue iq{};
    iq.n = 4;
    fillEv(iq.evs[0], 6, 1.0);       // IN activo
    fillEv(iq.evs[1], 5 /*P_HPF*/, 0.0);   // HPF OFF
    fillEv(iq.evs[2], 1, 0.0);       // makeup 0
    fillEv(iq.evs[3], 3 /*P_RELEASE*/, 0.0);  // release 0.1 s (el AUTO lento
                                              // enmascararia la comparacion)
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t prA = mkProc(&INQ);
    p->process(p, &prA);
    clap_process_t idleH = mkProc(&EMPTYQ);
    for (int k = 0; k < 40; ++k) p->process(p, &idleH);
    double rOff = rms(outL, N);
    InQueue iq2{};
    iq2.n = 2;
    fillEv(iq2.evs[0], 5, 5.0);      // HPF 185
    fillEv(iq2.evs[1], 3, 0.0);
    const clap_input_events_t INQ2 = {&iq2, InQueue::size, InQueue::get};
    clap_process_t prB = mkProc(&INQ2);
    p->process(p, &prB);
    for (int k = 0; k < 40; ++k) p->process(p, &idleH);
    double rOn = rms(outL, N);
    printf("       60Hz: rms HPFoff=%.4f HPF185=%.4f\n", rOff, rOn);
    CHECK(rOn > rOff * 2.0, "HPF 185 quita graves del sidechain (menos GR)");
  }

  // conmutacion OS: dip corto (~3 ms), sin segundo hueco, sin clics
  {
    InQueue iq{};
    iq.n = 3;
    fillEv(iq.evs[0], 6, 1.0);   // IN activo
    fillEv(iq.evs[1], 7, 0.0);   // OS OFF
    fillEv(iq.evs[2], 0 /*P_THRESHOLD*/, 8.0);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    for (uint32_t i = 0; i < N; ++i) {
      double s = 0.5 * sin(2 * M_PI * 258.3984375 * i / 44100.0);  // 3 periodos exactos por bloque: sin artefacto de frontera
      inL[i] = inR[i] = (float)s;
    }
    clap_process_t prS = mkProc(&INQ);
    p->process(p, &prS);
    clap_process_t idleO = mkProc(&EMPTYQ);
    for (int k = 0; k < 30; ++k) p->process(p, &idleO);   // estabilizar

    auto analyze = [&](std::vector<float> &v, const char *tag) {
      double maxJump = 0; int run = 0, maxRun = 0;
      for (size_t i = 1; i < v.size(); ++i) {
        double d = fabs((double)v[i] - v[i - 1]);
        if (d > maxJump) maxJump = d;
        if (fabs(v[i]) < 0.004) { if (++run > maxRun) maxRun = run; } else run = 0;
      }
      printf("       OS %s: salto max=%.4f, silencio max=%d muestras (%.1f ms)\n",
             tag, maxJump, maxRun, 1000.0 * maxRun / 44100.0);
      return std::make_pair(maxJump, maxRun);
    };

    // --- activar OS ---
    InQueue iq2{}; iq2.n = 1; fillEv(iq2.evs[0], 7, 1.0);
    const clap_input_events_t INQ2 = {&iq2, InQueue::size, InQueue::get};
    clap_process_t prT = mkProc(&INQ2);
    std::vector<float> cap;
    for (int k = 0; k < 6; ++k) {
      memset(outL, 0, sizeof outL);
      p->process(p, &prT);
      prT.in_events = &EMPTYQ;      // el evento solo en el primer bloque
      cap.insert(cap.end(), outL, outL + N);
    }
    auto on = analyze(cap, "OFF->ON ");
    // --- desactivar OS ---
    InQueue iq3{}; iq3.n = 1; fillEv(iq3.evs[0], 7, 0.0);
    const clap_input_events_t INQ3 = {&iq3, InQueue::size, InQueue::get};
    clap_process_t prU = mkProc(&INQ3);
    cap.clear();
    for (int k = 0; k < 6; ++k) {
      memset(outL, 0, sizeof outL);
      p->process(p, &prU);
      prU.in_events = &EMPTYQ;
      cap.insert(cap.end(), outL, outL + N);
    }
    auto off = analyze(cap, "ON->OFF");
    CHECK(on.first < 0.05 && off.first < 0.05, "conmutar OS no produce clic (salto <0.05)");
    CHECK(on.second < 220 && off.second < 220, "silencio de conmutacion < 5 ms (sin 2º hueco)");
    // volver a defaults relativos al test siguiente
    InQueue iq4{}; iq4.n = 2;
    fillEv(iq4.evs[0], 6, 1.0); fillEv(iq4.evs[1], 0, 0.0);
    const clap_input_events_t INQ4 = {&iq4, InQueue::size, InQueue::get};
    clap_process_t prR = mkProc(&INQ4);
    p->process(p, &prR);
    for (int k = 0; k < 10; ++k) p->process(p, &idleO);
  }

  // true-peak L/R dominante: señal solo por L comprime igual que en L+R suma
  // (comprobación suave: salida con L-only < salida con ambos canales)
  // automatisation events no re-emitidos
  CHECK(g_pushed == 0, "no se re-emiten eventos que envió el host");

  // value_to_text
  char buf[64];
  prm->value_to_text(p, 2, 4.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "10 ms"), "value_to_text attack 10 ms");
  prm->value_to_text(p, 3, 4.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "AUTO"), "value_to_text release AUTO");
  prm->value_to_text(p, 4, 2.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "10 : 1"), "value_to_text ratio 10 : 1");
  prm->value_to_text(p, 5, 0.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OFF"), "value_to_text hpf OFF");
  prm->value_to_text(p, 7, 1.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OS x4 On"), "value_to_text OS On");

  // state round-trip
  {
    InQueue iq{};
    iq.n = 5;
    double vals[5] = {-8.5, 4.25, 1.0, 2.0, 0.0};  // thr, make, atk, rel, ratio
    for (int i = 0; i < 5; ++i) fillEv(iq.evs[i], i, vals[i]);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t prS = mkProc(&INQ);
    p->process(p, &prS);
  }
  MemOut mo;
  clap_ostream_t ost = {&mo, mo_write};
  CHECK(stx->save(p, &ost) && mo.s.find("gcomp1") == 0, "state.save");
  {
    InQueue iq{};
    iq.n = 6;
    double zeros[6] = {0, 0, 0, 0, 0, 1};
    for (int i = 0; i < 6; ++i) fillEv(iq.evs[i], i, zeros[i]);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t prR = mkProc(&INQ);
    p->process(p, &prR);
  }
  MemIn mi{mo.s.data(), mo.s.size(), 0};
  clap_istream_t ist = {&mi, mi_read};
  CHECK(stx->load(p, &ist), "state.load");
  double v = 0;
  prm->get_value(p, 0, &v);
  CHECK(v == -8.5, "threshold restaurado desde state");
  prm->get_value(p, 1, &v);
  CHECK(v == 4.25, "make-up restaurado desde state");

  // GUI PNG offscreen
  auto render = (int (*)(const char *, const double *, double))dlsym(lib, "apolo_gcomp_render_png");
  CHECK(render != nullptr, "simbolo apolo_gcomp_render_png");
  if (render) {
    double shown[8] = {4, 6, 2, 4, 2, 3, 1, 1};  // OS=1: se ve el LED rojo del logo
    CHECK(render("gui_preview.png", shown, 8.3) == 0, "render gui_preview.png");
    // A/B de texturas: misma escena con y sin capas realistas
    auto setTex = (void (*)(int))dlsym(lib, "apolo_gcomp_set_texfx");
    if (setTex) {
      setTex(0); CHECK(render("gui_A_plano.png", shown, 8.3) == 0, "render A (plano)");
      setTex(1); CHECK(render("gui_B_texturas.png", shown, 8.3) == 0, "render B (texturas)");
      setTex(0);
    }
    CHECK(render("gui_default.png", nullptr, 0.0) == 0, "render gui_default.png");
  }

  p->stop_processing(p);
  p->deactivate(p);
  p->destroy(p);
  entry->deinit();
  dlclose(lib);

  printf(g_fail ? "\nRESULTADO: HAY FALLOS\n" : "\nRESULTADO: TODO OK\n");
  return g_fail;
}
