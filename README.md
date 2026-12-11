# PA Mischpult
A digital mixer deck which can interface via our own RT-Link interface to the RT PA. 

Repo contains graphics for the touch screen as well as source code for the mainboard of the digital mixer. 

## DMX

All DMX passes through the ATxMega256A3U. Both SP3T switches (PE4–PE7) permanently connect the µController TX pins to the output sockets.

| Signal | Pin | Peripheral |
|---|---|---|
| DMX_USBIN (Madrix NEO / FTDI, selected by PA0) | PC2 | USARTC0 RX |
| DMX_Directin (XLR + RS485) | PC6 | USARTC1 RX |
| DMX_PAOUT | PC3 | USARTC0 TX |
| DMX_Strobe | PC7 | USARTC1 TX |

### Modules (`Mainboard/Mischpult`)
- `dmx_tx.c` – transmitter for both outputs. Timer TCD0 runs the frame sequence every 25 ms (40 fps): break 100 µs, mark after break 12 µs, then DMA CH2 (PA) / CH3 (Strobe) send start code + 512 channels. Each output has a double buffer.
- `dmx_rx.c` – receiver for the selected input. DMA CH0 copies every byte into a frame buffer. The RX pin drives event channel 0, which restarts timer TCC1 on every edge; 60 µs without an edge on a low line is a break and re-arms the DMA. Three frame buffers avoid tearing. After 1 s without a frame the last frame is held.
- `dmx_compose.c` – builds the output frame once per 25 ms from the received frame and the DMX page settings; DMX_Strobe always mirrors DMX_PAOUT. Contains the fixture patch table.
- `dmx.c` – DMX page settings and input selection.
- Timer TCC0 (100 ms) drives the UI refresh and the receiver timeout.

### Behaviour (highest priority first)
1. **Work light** – all 512 channels at master level.
2. **Effect button held** (works with Link on or off) – the scope flashes once per period (1–20 Hz from the frequency slider):
   Flash = full white, Puke = random color per pixel, Strobe = current colors (white if no color is set).
3. **Link on** – the scope shows the R/G/B color × master; Solid = steady, otherwise strobing at the frequency slider. Nothing selected = dark.
4. **Otherwise** – the received frame passes on unchanged.

Both outputs always send the same frame. The **scope** is set with the Group / Global button:
**Group** (off, default) = only the defined addresses of the PA elements, the rest of the frame is the received data;
**Global** (on) = the whole DMX universe as R-G-B pixels from channel 1 (1 = R, 2 = G, 3 = B … 511 = R, 512 = G).

### Patch
All fixtures are chains of R-G-B pixels, defined in `dmx_patch[]` in `dmx_compose.c` (currently channels 297–455):
Flasher 297, Top 300/309/318/327, Bass left 336/351/363, Bass right 378/393/405, SubSub 420/435/438/453.

### Touch codes (`react_A` in `display.c`)
| Code | Function |
|---|---|
| 210 / 211 | input USB / XLR |
| 212 / 213 | scope Global / Group: Link colors and effects on the whole universe / only the defined addresses |
| 214 | work light |
| 215 / 216 / 217 (release 220 / 221 / 222) | Flash / Puke / Strobe |
| 223–226 / 227–230 | R / G / B / Solid on / off |
| 232 / 233 | Link on / off |
| 240 / 242 | USB interface Madrix / FTDI (setup page) |

### Notes
- Clearing USART TXEN turns the TxD pin into an input in hardware. The break generation therefore sets the pin direction to output again (`dmx_tx.c`).
- `eDIP_AJ` touch switches need a non-zero OFF code, otherwise they never report being switched off.

### Build and flash
```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File build.ps1 -Configuration Debug
atprogram -t atmelice -s J41800117769 -i JTAG -cl 7500khz -d atxmega256a3u program -fl -f .vscode-build\Debug\Mischpult.elf --verify
```
