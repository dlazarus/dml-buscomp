# DML BUS-COMP

> [!NOTE]
> **Nota del autor:** no sé programar. Este plugin está hecho íntegramente con *vibe coding* (lo escriben agentes de IA bajo mi dirección, y yo lo pruebo a diario en REAPER). Tampoco soy un experto en GitHub: tenlo en cuenta al leer el código; si abres un issue y tardo en responder, no es desidia — estoy aprendiendo. Mi intención es compartir: como amante del software libre, quiero que cualquiera pueda usarlo, clonarlo y mejorarlo.

<table><tr>
<td width="62%" valign="top">

**DML BUS-COMP** es un compresor de estéreo para bus en formato **[CLAP](https://clap.audio)**
para **Linux (x86‑64)**: C++17 + Cairo, sin frameworks. Está inspirado en los compresores de bus
**SSL G‑Series / 4000 E**, con las leyes de detección y balística ajustadas contra **medidas reales
de hardware** (serie G384) — la metodología está en `docs/CALIBRACION.md` y `docs/CIRCUITO.md`.

El VU es analógico de verdad: aguja con balística IEC 60268‑17 (media eléctrica τ 65 ms, péndulo
1,1 Hz ζ 0,8 → *overshoot* ~1,3 % igual que la máquina). La luz roja del logo indica
**oversampling ×4** activo.

</td>
<td width="38%" valign="top" align="center">

<img src="docs/screenshot.png" alt="Frontal de DML BUS-COMP con la aguja del VU desviada por la compresión y la luz del oversampling encendida" width="185">

</td>
</tr></table>

## Qué trae

- **THRESHOLD / MAKE UP / RATIO (2·4·10) / ATTACK (0,1–30 ms) / RELEASE (0,1–1,2 s + AUTO) / HPF (30–185 Hz + OFF)**, como en la serie 4000 E.
- Detección con **dos ramas** (rápida/lenta) al estilo del circuito real (carga y reposo), filtrado HPF pre‑detector.
- **AUTO‑release** con la forma de cola medida en el hardware.
- **Oversampling ×4** conmutable (clic en el logo) con conmutación sin clics audibles.
- **VU de compresión** con física de aguja + botón **IN** (bypass real, con ganancia compensada).
- Calibración −18 dBFS = 0 dBu de referencia de consola.
- Versión visible en la esquina inferior derecha del frontal (y en el descriptor CLAP).

## Requisitos

- **Linux x86‑64** con `libcairo` y `libX11` (cualquier distro de escritorio; la GUI funciona bajo **Wayland vía XWayland**).
- Host con soporte **CLAP**: probado en **REAPER 7.84+**. Otros hosts CLAP deberían funcionar; REAPER es la referencia.

## Instalación (usuario)

1. Descarga el zip de la [última release](../../releases) (p. ej. `dmdbuscomp-v0.1.0-linux-x86_64.zip`).
2. Descomprime y copia `dmdbuscomp.clap` a `~/.clap/`.
3. En REAPER: **Track → FX → Add → CLAP → DML BUS-COMP** (p. ej. en el bus maestro).

## Compilar desde el código

Dependencias (Arch): `cmake gcc cairo libx11 pkg-config` (Debian/Ubuntu: `build-essential cmake libcairo2-dev libx11-dev pkg-config`).

```bash
./build.sh          # → build/dmdbuscomp.clap + build/clap_host_test
./build.sh install  # además copia a ~/.clap/
```

`build.sh` clona las cabeceras CLAP 1.2.9 en `third_party/clap` si faltan, compila y ejecuta el
**mini‑host de pruebas** (params, audio, estado, render de GUI). Debe terminar con `RESULTADO: TODO OK`.

## Pruebas sin DAW

```bash
cd build
./clap_host_test dmdbuscomp.clap  # batería + genera gui_default.png / gui_preview.png
./probe_ar ./probe_curve ./probe_hpf ./probe_meter ./probe_thd   # ataque/release, curva de transferencia,
                                                                 # HPF del detector, balística del VU, THD
```

> Nota: `probe_dataset` es el único test que compara contra medidas del hardware G384; necesita el
> dataset de calibración (`data/cal`, no incluido en el repo). Sin él, se omite.

## Licencia y marcas

- Código: **GPL‑3.0** (ver `LICENSE`).
- **DML BUS-COMP es un proyecto independiente, educativo y no comercial.** Está *inspirado* en el
  SSL G‑Series / 4000 E; no está afiliado, autorizado ni respaldado por Solid State Logic. "SSL" es
  marca de Solid State Console Labs.
