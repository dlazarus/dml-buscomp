# DML BUS-COMP — clon del compresor de bus SSL 4000 E (CLAP)

Compresor de bus estéreo estilo SSL 4000 E Series ("Quad Compressor",
cards 82E26/82E27) para REAPER/Linux, en formato **CLAP** (C++17 + Cairo,
sin frameworks).

## Características

- **Detector** L+R (suma antes del rectificador, como el original) con
  true-peak y HPF de sidechain OFF/30/60/105/125/185 Hz.
- **Rodilla** dependiente del ratio (log-domino), calibrada contra el
  dataset de tensión de control del hardware G384
  ([bthomp23/SSL_bus_compressor_control_voltage_dataset](https://huggingface.co/datasets/bthomp23/SSL_bus_compressor_control_voltage_dataset)):
  rampas 2:1/4:1/10:1 con error medio 0.09–0.23 dB.
- **Ratios E puros 2/4/10**, attack .1/.3/1/3/10/30 ms, release
  .1/.3/.6/1.2/**AUTO** (AUTO = red de dos polos program-dependent
  ajustada contra las colas CV reales: share rápido A=1−1.3·v/T).
- **VCA** con 2º armónico −75 dB dominante (gyraf) y CV filtrada.
- **IN apagado = bypass puro**: sin compresión **ni make-up**, para A/B con
  niveles iguales (rampa anti-clic 2 ms). Único desvío deliberado del original
  (en la consola el make-up seguía activo en bypass); ver `docs/ESPEC.md` §4.
- **VCA con 2º armónico −75 dB** — única distorsión del modelo; **no** hay
  emulación de transformadores.
- Medidor VU 0–20 dB "dB COMPRESSION" con aguja amortiguada (~25 FPS).
- Oversampling x4 opcional (FIR polifásico, toggle "OS x4" bajo el IN).
- GUI vectorial pura (Cairo) inspirada en el frontal del SSL 500 G-Comp
  con etiquetas de la serie 4000 E. Ventana X11 reparent (XWayland).

## Construir e instalar

```sh
./build.sh            # cmake + make; mini-host y probes
./build.sh install    # copia a ~/.clap/dmdbuscomp.clap (y borra el ssl-bus-comp.clap viejo)
```

Verificaciones:

```sh
./build/clap_host_test build/dmdbuscomp.clap   # mini-host CLAP
./build/probe_dataset                            # oracle CV del hardware
./build/probe_curve | probe_ar | probe_thd | probe_hpf | probe_meter
```

## Referencia de nivel: 0 VU = −18 dBFS

La escala del THRESHOLD está anclada a la referencia clásica: **knob 0 = umbral
en −18 dBFS a 4:1** (= 0 VU / +4 dBu en una consola alineada). El knob desplaza
la curva 1:1, y las diferencias de umbral entre ratios son las medidas del
hardware (a knob 0: 2:1 ≈ −24.8, 10:1 ≈ −14.7 dBFS). Puntos de partida para una
mezcla con picos nominales a −18:

| Receta | Ratio | THRESHOLD (knob) | GR esperada en picos |
|---|---|---|---|
| pegamento suave (solo picos) | 4:1 | +7…+12 (umbral −15…−10) | 1–3 dB |
| SSL clásico de disco | 4:1 | +2…+6 (umbral −16…−12) | 3–5 dB |
| apretado / efecto | 10:1 | +4…+10 | 5–8 dB |

Attack 10–30 ms y release .3/.6/AUTO para bus; make-up compensando la GR media.
Con IN apagado no se aplica make-up (bypass puro, A/B nivelado).

## Uso en REAPER

Insertar `CLAP: DML BUS-COMP (DML)` en un bus. Parámetros: Threshold
−20..+20, Make Up −5..+15, Attack/Release/Ratio/HPF con detentes, IN
(bypass puro: sin make-up), OS x4. Interacción: arrastre vertical, rueda
=paso fino, doble clic=valor nominal. Proyecto de prueba:
`test-reaper-dml-buscomp.rpp` (necesita `Media/sine220.wav` junto al .rpp).

## Documentación

- `docs/PLAN.md` — fases y estado
- `docs/CIRCUITO.md` — topología real (gyraf, GroupDIY, DAFx26)
- `docs/ESPEC.md` — especificación y detentes
- `docs/CALIBRACION.md` — ajuste contra el dataset + errores residuales
- `docs/HANDOFF.md` — estado de sesión (reanudar el proyecto)
