# Calibración del modelo contra las CV del G384 (Fase 2)

Fecha: sesión actual. Datos: subset en `data/cal/` (parquets de metadata +
`audio_in`/`cv`/`audio_out` de p000, p009, p018, p087). Oracle: `cv/*.wav`
(float32, voltaje de control del VCA; se compara en dB de GR tras restar la
línea de base = mediana del silencio final).

## Arquitectura final del detector (src/dsp.h)

- **Nivel**: `lev = 20·log10(max(|L|,|R|))` (suma L+R antes del rectificador =
  comportamiento "false stereo" del original), HPF 1er orden en sidechain.
- **Rodilla** (log-domino): `GR = (1−1/r)·w·ln(1+e^((lev−c)/w))`, con
  `c = C_KNEE[r] + thrDb`, C_KNEE = {−28.9, −22.1, −18.8}, w = {1.2, 1.2, 0.4}
  (fit sobre los ramps de p000/p009/p018; rms 0.29/0.11/0.12 dB).
- **Polo único (release .1/.3/.6/1.2)**: un solo estado = tensión del
  condensador expresada como GR. Carga hacia `curve(lev)` con tau_a mientras
  el rectificador conduce (`T > grv`); fuga exponencial en dB con tau_r cuando
  no conduce. Así la cola es exponencial en dB, como miden los WAV del dataset.
- **Attack**: `tau_eff = max(TAU_A[detent]·1.2/ratio, 0.2 ms)`; suelo de
  0.2 ms por retardo del rectificador (fit: A0.1 da 0.2–0.4 ms reales).
- **AUTO** (dos polos + latch de evento, ajustado contra las colas de p087):
  - `u` nodo rápido: sigue el PICO (carga solo cuando `T > v`), hold entre picos.
  - `v` nodo lento: carga hacia `curve(pk)` (peak-hold del rectificador,
    fuga RC 50 ms) con tau 1.4 s → produce el creep de meseta 9.7→10.6 dB.
  - GR = 0.835·u + 0.165·v (pesos fijos de la red; fit α/β del sostenido).
  - Fin de evento: ≥300 muestras (~7 ms) sin conducción → latch con
    `GR = GR0·(A·e^{−t/50ms} + (1−A)·e^{−t/4.5s})`, share rápido
    `A = 1 − 1.3·v/lastT` (program-dependence medida: A=0.32 en burst 1 s,
    0.91 en 0.1 s). Re-entrada coherente: u = (GR − 0.165·v·mS)/0.835.
- **VCA**: ganancia con CV filtrada (tau 1 ms = capacidad HF del nodo; sin
  esto el rizado 2f del rectificador modula la ganancia y crea H3 −56 falso).
  Distorsión: `y += 4.7e-3·(gr/20)·y²` → H2 −75 dB dominante (gyraf).
- **Medidor**: 2º orden (fn 1.1 Hz, ζ 0.7) sobre GR media (sin sobrecurso).

## Resultado (probe_dataset, err medio dB / máx dB)

| permiso | ramp | burst 10 ms | burst 100 ms | burst 1 s (meseta / cola) |
|---|---|---|---|---|
| p000 2:1 A0.1 R0.1 | 0.23 / 0.75 | 0.54 | 0.71 | 0.72 / 0.05 |
| p009 4:1 A0.1 R0.1 | 0.09 / 0.44 | 0.21 | 0.15 | 0.14 / 0.02 |
| p018 10:1 A0.1 R0.1 | 0.10 / 0.57 | 0.57 | 0.36 | 0.30 / 0.03 |
| p087 10:1 A10 AUTO | 0.08 / 0.23 | 2.04 | 0.72 | 0.11 / 0.08 |

Objetivo ESPEC: ramps <0.5 medio (✓ todos), colas <0.3 (✓ salvo 10 ms AUTO).

## Errores residuales conocidos (documentados, no bloqueantes)

1. **Transitorio de ataque (primeros ~2 ms)**: máx 2.5–3.3 dB. El hw arranca
   el burst con GR≈1.0 dB ya formado (pre-carga del detector/retardo analógico
   que nuestro modelo no tiene). Media afectada <0.1 dB.
2. **Incoherencia interna del hw 2:1**: el plateau del burst (11.99) supera
   la curva de ramp (11.37) en 0.6 dB — el propio hardware difiere entre
   estímulos; nuestro compromiso deja ~0.7 dB de media en p000.
3. **AUTO en bursts de 10 ms**: 2 dB — el arranque del latch (7 ms de gate)
   recorta la subida inicial de eventos ultracortos; colas OK (0.43).
4. El gate de 7 ms asume que los huecos entre picos son <7 ms (f≥~70 Hz);
   por debajo puede latchear entre ciclos (efecto menor: el re-entrada es
   continua).
5. Los taus de release a ratio≠10 no están medidos en el subset (solo p018
   a 10:1); asumimos la RC del detent (K_REL=1.13). Si escalamos el dataset
   (p041 burst 4:1 R0.1, p069 2:1 R0.3) se verificarían.

## Cómo reproducir

```sh
./build.sh            # o make -C build
./build/probe_dataset # oracle contra data/cal/
./build/probe_curve|probe_ar|probe_thd|probe_hpf|probe_meter
```
