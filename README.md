<!-- ingot:banner:start (written by Ingot, changes here are replaced) -->
![Xtail](docs/ingot/banner.jpg)
<!-- ingot:banner:end -->

# Xtail

<!-- ingot:board:start (written by Ingot, changes here are replaced) -->
<p align="center"><img src="docs/ingot/board-3d.png" alt="3D view of the board" width="720"></p>

| Top | Bottom |
|:---:|:---:|
| ![Top](docs/ingot/board-top.png) | ![Bottom](docs/ingot/board-bottom.png) |

## Board

| | |
|---|---|
| Revision | A |
| Date | 2026-12-24 |
| Size | 78.50 × 38.50 mm |
| Layers | 2 |
| Thickness | 1.60 mm |
| Finish | ENIG |
| Parts | 41 placed, 21 unique, 0 not fitted |
| ERC | 3 errors, 22 warnings |
| DRC | 1 errors, 1 warnings, 1 excluded |
| KiCad | 10.0.9 |

## Downloads

**[v1.0](https://github.com/Krishnawa/Xtail/releases/tag/v1.0)** has the files to build this board: Gerbers, parts list, placement, 3D model and drawings. [All releases](https://github.com/Krishnawa/Xtail/releases)

## File structure

```text
Xtail/
├── docs/            4 files
├── README.md
├── Xtail.kicad_dru  design rules
├── Xtail.kicad_pcb  board layout
├── Xtail.kicad_pro  KiCad project, open this one
└── Xtail.kicad_sch  schematic
```

Inside the release zip:

```text
Xtail_RevA_2026-12-24_v1.0/
├── 00_Documents/            schematic, assembly and fabrication PDFs
├── 01_Renders/              pictures of the board
├── 02_Plots/                every layer and drawing as PDF or SVG
├── 03_3D/                   STEP models
├── 04_Production/           what the board manufacturer needs
│   ├── BOM/                 parts lists
│   ├── Drill/               drill files
│   ├── Gerbers/             Gerber and drill files
│   ├── Netlist/             netlists
│   └── PnP/                 pick and place positions
└── 05_Reports/              ERC and DRC reports
```

<sub>Made with [Ingot](https://github.com/Krishnawa/FORGE/tree/main/ingot) for KiCad.</sub>
<!-- ingot:board:end -->
