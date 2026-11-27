# ESPEC.md — especificación cerrada del Apolo G-Comp (E pura)

Decisiones de proyecto (27-nov-2026). Fuentes: `docs/CIRCUITO.md`.

## 1. Detents y rangos de cara al usuario

| Control | Valores (detents) | Default | Fuente |
|---|---|---|---|
| THRESHOLD | continuo −20..+20 dB | 0 | spec tarjeta E (gyraf: −20..+20 dBm); frontal de referencia marca −20/0/+20 |
| MAKE UP | continuo −5..+15 dB | 0 | XLogic G Series (el rack "como el de consola"): −5..+15 |
| ATTACK | .1 / .3 / 1 / 3 / 10 / 30 ms | 10 ms | consola/E y G384 (idénticos) |
| RELEASE | .1 / .3 / .6 / 1.2 / **AUTO** s | AUTO | ídem (el 2.4 s "Auto" de gyraf es el modo auto de 2 constantes) |
| RATIO | 2 / 4 / 10 | 4 | **E pura** (sin 1.5 ni AUTO) |
| HPF sidechain | OFF / 30 / 60 / 105 / 125 / 185 Hz | OFF | frontal de referencia (= módulo SSL 500; la consola no lo tenía) |
| IN (bypass) | on/off | on | ver §4 |
| Oversample ×4 | 0/1 (toggle en el logo) | 0 | propio (como el Neve) |

VU: GR lineal 0–20 dB (ticks 0/4/8/12/16, fondo 20), aguja con balística ~1 s.

## 2. Parámetros CLAP

| id | nombre | rango | default |
|---|---|---|---|
| 0 | Threshold | −20..+20 dB | 0 |
| 1 | Make Up | −5..+15 dB | 0 |
| 2 | Attack | idx 0..5 (.1/.3/1/3/10/30 ms) | 4 (10 ms) |
| 3 | Release | idx 0..4 (.1/.3/.6/1.2/AUTO) | 4 (AUTO) |
| 4 | Ratio | idx 0..2 (2/4/10) | 1 (4) |
| 5 | HPF | idx 0..5 (OFF/30/60/105/125/185) | 0 |
| 6 | Bypass (IN) | 0/1 (1 = procesando) | 1 |
| 7 | Oversample ×4 | 0/1 | 0 |

## 3. Estructura DSP (caja blanca, ver CIRCUITO §7)

```
L,R ──► VCA_audio (gain = −GR + makeup) ──► salida L,R
             ▲ GR_dB
detección:   │  rect|·| por canal → max(L,R) dominante → (HPF SC antes del rect)
             │  → suma offset THRESHOLD y ganancia RATIO → lazo A/R:
             │     carga (attack): tau_a(R_attack)
             │     descarga (release): tau_r; AUTO = rama 42.8 ms + rama 5.1 s
             └─ VCA dummy (feedback): la GR aplicada realimenta el detector
```

- Detector **dominante true-peak** de onda completa (documentación oficial SSL +
  paper); la variante "suma L+R antes de rectificar" de la 4000E se documenta en
  CIRCUITO §2 pero no se implementa (el dataset no la distingue y SSL oficial la
  abandonó).
- Ley estática: GR = (1 − 1/ratio)·soft_knee(level_det + off(ratio) − thr_ctrl)
  con curvatura crecientes al bajar ratio; targets desde las rampas p000/p009/p018.
- Off(ratio) anclado a los umbrales funcionales medidos (mismo wiper 3.65 V):
  2:1 −33.9, 4:1 −23.9, 10:1 −18.9 dB (Δ rel. −10/0/+5 dB).
  **Anclaje**: umbral de control 0 dB del plugin ≡ configuración medida del G384
  (wiper 3.65 V); 0 dBFS ≡ 0 dBFS del dataset.
- Tau attack medidos (R×470n): 0.385/1.27/3.85/12.7/38.5/126.9 ms; en AUTO el
  condensador lento añade tau_a·(6.8µ/470n)≈14.5× al ramo lento.
- Tau release medidos: 84.6/126.9/263.2/564 ms; AUTO: 42.8 ms (rápida) + 5.1 s
  (lenta), con la lógica program-dependent ajustada contra el CV de p087.
- THD: H2 ~ −75 dB con GR profunda (proporcional a GR) — se modela como no
  linealidad suave en el VCA; OS ×4 para el aliasing.

## 4. Bypass (IN)

- **Implementado**: IN off = bypass puro — ni compresión **ni make-up** (g=1.0),
  con rampa de ganancia anti-clic de ~2 ms. Motivo: comparación A/B del nivel
  comprimido vs. original sin que el make-up envene la subida (decisión del
  usuario, 27-nov; host lo verifica: "bypass ignora el make-up (unidad)").
- *Nota histórica*: el hardware no se comportaba así — gyraf: "the makeup gain
  pot is active all the time, so when bypassed there's excess gain"; guía 500:
  "the main VCA is permanently in circuit; the sidechain is enabled by the IN
  switch". Aquí nos desviamos deliberadamente por usabilidad; la GR y la aguja
  sí se comportan como el original (sidechain descongelado, aguja a 0).

## 5. Meter

- Aguja: primera + segunda ordem (critically damped ~1 Hz de ancho, sobreexcurso 2 %
  en pasos bruscos), entrada = GR_dB suavizada 300 ms. Objetivo: parecerse al Sifam
  AL29 (promedio 300 ms).

## 6. Verdad de campo (targets de calibración, fase 2)

Con `data/cal` (p000/p009/p018 rampas; p018/p087 bursts):

1. Curva estática (CV de rampas, tramo cuasi-estático): error medio |ΔGR| < 0.5 dB
   en 2:1 y 4:1, < 0.3 dB en 10:1 sobre −40..0 dBFS.
2. Umbral funcional (despegue de la CV): ±1 dB por ratio.
3. Attack (burst 10 ms, pendiente inicial de GR): constante dentro de ±15 %.
4. Release simple (cola de bursts, tau): dentro de ±10 % de los tau medidos.
5. AUTO (CV bursts p087): forma de la trayectoria — rápida al principio, lenta
   después; error RMS de GR < 1 dB en la cola de 1 s.
6. Retardo lineal (MLS): ~0 (nuestro camino sin OS) / 1.3 ms con OS (como el Neve).

## 7. Fuera de alcance (v1)

LINK, EXT key, MIX, AUTO ratio/attack, headroom, FLAM/suma E, Oxford mod,
limitador, RMS alternativo, estereo dual-mono.
