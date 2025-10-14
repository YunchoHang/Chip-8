# CHIP-8 Emulator
Wanted to play some few classic games so I tried to build a small working emulator for the CHIP-8 VM.

## Installation
1. Clone the repo
```
git clone git@github.com:YunchoHang/Chip-8.git

cd Chip-8
```

2. Install dependencies 
* requires C compiler like gcc and SDL2

3. Build using `make`

> [!TIP]
> If you want other CHIP-8 ROMs you can download it from https://github.com/kripod/chip8-roms/tree/master and Place it in the roms/ directory 

---

## Usage
Run the emulator with the ROM file.\
`./chip8 roms/filename.ch8`

**Keyboard Layout**

| 1 |  2  |  3 |  4 |
|---|:---:|----|---:|
| q |  w  |  e |  r |
| a |  s  |  d |  f |
| z |  x  |  c |  v |

> [!NOTE]
> These are the only keys you will need to use CHIP-8

---
## Screenshots
![CHIP-8 render testing using IBM logo](/assets/images/c1.png)\
![Ping Pong](/assets/images/c2.png)\
![GOAT Tetris](/assets/images/c3.png)

