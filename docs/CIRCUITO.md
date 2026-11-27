# CIRCUITO.md — el compresor de bus SSL 4000 (evidencias para el modelado)

Fuentes leídas íntegramente el 27-nov-2026. Cada afirmación lleva su fuente.

## 1. Topología general (aceptada por todas las fuentes)

- El "Quad compressor" de las 4000 (tarjetas 82E26/82E27 en la consola, módulo
  Compressor/Limiter del centro) es un VCA estéreo con detección **dominante/sumada**
  y lastrado rápido, usado en el bus principal. Gyraf (clon del 4000E real):
  "The SSL mixbus compressor is an integral part of the mixer's main quad fader and
  autofade system - cards 82E26 and 82E27" — gyraf.dk/gy_pd/ssl/ssl.htm.
- **Arquitectura híbrida feed-forward/feed-back con VCA "dummy"**: el sidechain toma
  señal de entrada, la pasa por un VCA de seguimiento (dummy) y la rectifica; así el
  detector "ve" la GR que está aplicando el VCA principal y el lazo se comporta como
  realimentación, evitando el puro feed-forward. (gyraf: "sidechain VCA ... tracking
  dummy VCA ... combination of a feed-forward and a feed-back architecture, acting
  mostly as a feed-back compressor"; Sonimus "Ultimate Glue": detección tras el VCA,
  "transients tend to pass through before the VCA responds".)
- Camino de audio mínimo: entrada (5534) → VCA en corriente (27k) → I/V + driver
  (5532). Sin transformadores ni tubos. THD ≈ −75 dB, casi toda 2ª armónica (gyraf).
- VCAs reales: DBX 202/2150/2151 (o THAT2180/2181 como sustitutos), **ley dB-lineal**
  (corriente de control → dB de atenuación). El G384 medido en el dataset usa THAT202
  en el camino de audio y DBX2151 en el sidechain (paper DAFx26, §4.1).

## 2. Detector estéreo: dos variantes documentales

- **4000E de consola (gyraf)**: L+R se **suman antes de rectificar** con dos 47k →
  un solo rectificador de onda completa. Lonningdal (GSSL) llama a esto el defecto
  "Aarhus": bombea más cuando ambos canales llevan energía en las mismas frecuencias
  ("false stereo"); el mod "Oxford/Turbo" rectifica cada canal antes de sumar.
- **Versiones oficiales posteriores (SSL XLogic G Series rack, SSL 500 G-Comp, UAD)**:
  sidechain **"dominant"**: L y R se rectifican por separado con detectores de pico
  de onda completa y el canal más fuerte manda sobre la GR estéreo
  (XLogic G-Comp manual §4.1 "the loudest signal wins"; SSL 500 G-Comp guide:
  "independently rectified using a true peak full wave detector circuit, the dominant
  channel controls the gain reduction"; manual UAD: "independently rectified and
  compared in real time, the dominant (louder) channel controls the amount of gain
  reduction").
- El paper DAFx26 modela el G384 con "peak detector driven by the maximum
  instantaneous amplitude across channels" (una sola GR compartida).
- **Decisión de proyecto**: usar **dominante** (documentación oficial + paper; los
  datos de calibración son mono, así que no distinguen la variante; la suma E es la
  rareza que el HPF/los mods corregían).

## 3. Cadenas del sidechain y sus controles (gyraf + metadata del dataset)

Orden de bloques (gyraf, clon del 4000E): entrada → (HPF sidechain opcional) → VCA
dummy (umbral) → rectificador onda completa (TL074) → **offset/ganancia controlados
por el conmutador de RATIO** → red attack/release RC → buffer → (a) suma con DC de
MAKE UP → VCA de audio; (b) suma con DC de THRESHOLD → VCA dummy; (c) meter 1 mA
lineal (≈50 µA/dB, 20 dB a fondo).

- **THRESHOLD** = DC sumado al lazo (desplaza el nivel de entrada necesario).
- **RATIO** = cambia la ganancia del lazo de sidechain y **compensa el umbral**
  ("the ratio switch actually changes the threshold a bit to compensate", gyraf;
  manuales SSL: "the knee point purposely changes depending on the RATIO setting.
  Decreasing the RATIO setting lowers the effective threshold"). El rodilla es
  suave en 2:1 y casi dura en 10:1 (paper DAFx26 §3: "reasonable approximation at
  10:1 ... at lower ratios the transition becomes more gradual").
- **MAKE UP** = DC sumado a la tensión de control del VCA (ganancia post). En el
  original el make-up **sigue activo con el compresor bypassed** ("on the original
  SSL compressor the makeup gain pot is active all the time, so when bypassed there's
  excess gain", gyraf). En XLogic/500: el IN solo habilita el sidechain, el VCA
  siempre deja pasar el audio ("The main VCA is permanently in circuit; the
  compressor sidechain is enabled by the IN switch", guía SSL 500).
- **AUTO release = dos constantes (2 polos) → release program-dependent**
  (gyraf: "combining two release time constants (91k+6u8 and 750k+u47) ... short
  time constants for short programme peaks, but if compression is going on for a
  longer time, the slow time constant will set in"; paper DAFx26: "the AUTO release
  setting in the SSL compressor is implemented as a two-pole filter, yielding
  program-dependent release trajectories").

## 4. Valores de los componentes (dataset G384 real, `metadata_comp_vals` /
`metadata_permutation`, descargado en `data/cal/`)

Atajos: C_fast = 470 nF; C_slow (AUTO) = 6.8 µF.

| Attack nominal | R_attack | tau=R·470n |
|---|---|---|
| 0.1 ms | 820 Ω | 0.385 ms |
| 0.3 ms | 2.7 kΩ | 1.27 ms |
| 1 ms | 8.2 kΩ | 3.85 ms |
| 3 ms | 27 kΩ | 12.7 ms |
| 10 ms | 82 kΩ | 38.5 ms |
| 30 ms | 270 kΩ | 126.9 ms |

| Release nominal | R_descarga | tau=R·470n |
|---|---|---|
| 0.1 s | 180 kΩ | 84.6 ms |
| 0.3 s | 270 kΩ | 126.9 ms |
| 0.6 s | 560 kΩ | 263.2 ms |
| 1.2 s | 1.2 MΩ | 564 ms |
| AUTO | 91 kΩ (ráp.) + 750 kΩ (lento) | 42.8 ms / 5.1 s |

- En AUTO, el condensador lento de 6.8 µF afecta también a la carga de attack
  (Tau_attack_slow = R_attack·6.8 µF en las permutaciones auto).
- Nota: los tau RC **medidos** difieren del nominal de面板 (p. ej. 0.1 ms nominal
  ↔ 0.385 ms RC): el nominal de cara al usuario lo fija el diodo de 0.6 V del
  rectificador y el umbral del lazo; para el modelo usaremos los **tau medidos** como
  target y ajustaremos contra las CV de los bursts.
- En las 90 permutaciones, con el potenciómetro de umbral fijo en 3.65 V, el umbral
  efectivo (curva ramp) resultó: **2:1 → −33.9 dB, 4:1 → −23.9 dB, 10:1 → −18.9 dB**
  — es la cuantificación exacta de "el ratio desplaza el umbral" (+10 dB de 2→4,
  +5 dB de 4→10). Make-up de calibración ≈ +0.2 dB, trim factor ≈ 1.03.

## 5. Especificaciones de cara al usuario (manuales)

- **XLogic G Series Stereo Compressor** (SSL, manual 82S6XL051A; "the same centre
  section compressor as found in the SSL G, J and K Series consoles"):
  THRESHOLD ±15 dB; MAKE-UP −5..+15 dB; ATTACK .1/.3/1/3/10/30 ms; RELEASE
  .1/.3/.6/1.2/Auto s; RATIO 2/4/10; meter 0–20 dB (ticks 0 4 8 12 16, fondo 20);
  EXTERNAL SIDE-CHAIN (mono key) y AUTO FADE (no los hacemos); sin HPF de sidechain;
  THD+N < 0.008 % @ +4 dBu con comp. fuera; headroom > +28 dBu.
- **SSL 500 Series G-Comp** (guía oficial V2 2020, "based around the Bus Compressor
  found in the SL 4000 G Series console"): mismo core + **HPF de sidechain
  multiposición** (añadido moderno, ausente en el rack XLogic y en la consola).
- **Clon del 4000E (gyraf, spec de la tarjeta de consola)**: Ratio 2/4/10;
  Attack .1/.3/1/3/10/30 ms; Release .1/.3/.6/1.2/2.4(Auto); Make-up 0..+20 dB;
  Threshold −20..+20 dBm; entrada 50k, salida 100 Ω; FR <15 Hz–>35 kHz ±3 dB.
- **UAD SSL 4000 G Bus Comp (Legacy = la Emulation clásica)**: Threshold ±15,
  Make Up 0..+15, Attack .1/.3/1/3/10/30 ms, Release .1/.3/.6/1.2/Auto,
  Ratio 2/4/10, VU de GR tipo VU. La versión nueva añade SC HPF continuo 20–500 Hz
  (12 dB/oct), Mix y Headroom (modernos, no los hacemos).

## 6. Dataset DAFx26 (Thompson & Heilemann 2026)

- Hardware: SSL Logic FX **G384** (1991), servido y calibrado; el camino de
  dinámica es el mismo de las derivaciones del bus-comp (solo difiere E/S) (§4.1).
- CV capturado del control del VCA y **linealizado a dB de GR** (g_dB = a·CV, fit
  con 11 ráfagas de +4..+14 dB sobre el umbral).
- Señales: ramp 1 kHz −48→0 dB @ 1.6 dB/s (curva estática cuasi-estática y umbral
  funcional), bursts 1 kHz −40 dB (10 ms / 100 ms / 1 s) (attack/release y AUTO),
  MLS −40 dB (retardo/alineación).
- Confirmado: respuesta estática **curvada** (no rodilla dura), release
  program-dependent; a 10:1 la aproximación de rodilla dura es razonable.
- Nuestro subset (197 MB en `data/cal/`): metadata + `audio_in` de calibración +
  audio/CV de p000 (2:1 A.1/R.1), p009 (4:1), p018 (10:1), p087 (10:1 A10 AUTO).

## 7. Consecuencias para el DSP (resumen de diseño)

1. Detector de pico de onda completa por canal, dominante = máx(L,R) → una GR
   compartida. (Rectificado ≈ |x| en envolvente; sin RMS.)
2. Ballistics: carga (attack) con tau_attack por detent; descarga (release) con tau
   por detent; AUTO = dos ramas (42.8 ms + 5.1 s) con conmutación program-dependent
   a ajustar contra CV de p087.
3. Curva estática: ganancia GR = f(level − thr(ratio), ratio) con curvatura; thr
   efectivo sube +10 dB (2→4) y +5 dB (4→10) respecto del umbral "nominal"; a 10:1
   casi dura. Se ajustará contra las rampas (p000/p009/p018).
4. Ley del VCA dB-lineal: out_dB = in_dB − GR + makeup. Distorsión H2 ligera
   proporcional a GR (THD hardware −75 dB con GR; con OS x4 controlable).
5. HPF sidechain 1er orden RC escalonado (valores del frontal de referencia;
   ausente en el original de consola — lo tratamos como el HPF del módulo 500).
6. IN/bypass: al estilo original — el camino de audio pasa (unity) y el make-up
   sigue aplicado; el sidechain se desactiva. (Decisión ESPEC §4.)
7. Meter: GR en dB lineal 0–20, aguja con balística ~1 s (Sifam).
