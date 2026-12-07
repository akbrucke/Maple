![GitHub Release](https://img.shields.io/github/v/release/akbrucke/Maple?color=%23E11D48) [![Windows](https://custom-icon-badges.demolab.com/badge/Windows-0078D6?logo=windows11&logoColor=white)](#) [![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)](#)  

# Maple
Harmonic Mastering Console with 3-stage cascading saturation circuit and re-routable 2-band Baxandall EQ, using JUCE Framework and zldsp::fft, vibe-coded and then refined with a human touch

## Overview & Design Philosophy
Rather than relying on a single static saturation curve, Maple cascades three
independent analog-modeled gain stages in series and allows the equalizer to be inserted at any point
before, between, or after those stages.  

All nonlinear waveshaping and shelving filters operate inside a selectable 2x, 4x, or 8x linear-phase FIR
oversampling domain. Dry and wet signals are blended sample-accurately inside the oversampled loop,
ensuring zero phase shift or comb filtering at any parallel mix setting.  

## Features

### Saturation Models
Maple features four selectable saturation models, one per stage: **Tube, 73 Class-A, Vintage Tape, and FET.**  
They aren't generic ```std::tanh(x)``` waveshapers - each mode combines custom asymmetric transfer functions with frequency-dependent filtering and state memory tailored to the physical behavior of the four analog  
topologies, kept lightweight enough to cascade three stages in series inside an 8x linear-phase FIR oversampling loop.

### Baxandall Equalizer
A 2-band Baxandall mastering-grade EQ is included, which can be routed to four selectable positions in the saturation circuit. Placing the EQ before each saturation model results in unique breakup textures. For example, it can be used as a pre-emphasis EQ before the Vintage Tape model. The EQ is completely free of Nyquist cramping.

### Parallel Blend & 2X Drive
The plugin features a phase-exact Mix control for dialing in more aggressive settings to use in parallel, as well as a 2X Drive mode, and Shift + Drag control linking for the drive stages. The input and output trims are inverse-linked with Shift + Drag, so you can drive the plugin as hard as you want without volume swings.  

## Screenshots  

<img width="942" height="600" alt="Maple v1 2 0" src="https://github.com/user-attachments/assets/31dd6fb3-f2a4-439c-9031-637ecfc5722a" />  

## Installation
Currently, Maple is released for Windows (VST3, CLAP) and Linux (CLAP.) Mac releases are coming soon. To grab the latest prebuilt release, head to the [releases page.](https://github.com/akbrucke/Maple/releases) Included with the release download is a thorough user manual and a collection of presets.

## Building from Source (Windows)  

### Prerequisites
* **Git**
* **CMake 3.22 or newer**
* **Visual Studio 2022** (Community Edition or newer) with the **Desktop development with C++** workload installed

### Build Steps

1. Clone the repository
   
2. Open a terminal in the root folder and run  
`cmake -B build -G "Visual Studio 17 2022" -A x64`  
And then compile the release build:  
`cmake --build build --config Release`

3. Locate & Install the VST3/CLAP Plugin  
The finished VST3 bundle/CLAP plugin will be located in `build\Maple_artefacts\Release`  
Copy `Maple.vst3` into your system VST3 folder so your DAW can detect it.  
On Windows, this would be: `C:\Program Files\Common Files\VST3\`  
Or, for CLAP, copy `Maple.clap` into `C:\Program Files\Common Files\CLAP`  

## Building from Source (macOS, Apple silicon)

### Prerequisites
* **Xcode Command Line Tools**  
* **Homebrew**  
* **CMake 3.22 or newer**  
* **Ninja**  
(Full Xcode is not required)  

### Build Steps

1. Clone the repository  

2. Open a terminal in the root folder and run  
`cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`   
then `cmake --build build`  

3. Locate & Install the VST3/AU Plugin  
The finished VST3/AU bundles will be located in `build/Maple_artefacts/Release`  
Copy `Maple.vst3` into your system VST3 folder so your DAW can detect it.  
On macOS, this would be: `~/Library/Audio/Plug-Ins/VST3/`  
Or, for AU, copy `Maple.component` into `~/Library/Audio/Plug-Ins/Components/`  

## Building from Source (Linux)  

### Prerequisites  

- Maple requires standard C++ build tools along with X11, FreeType, ALSA, and WebKit/GTK to compile CLAP targets on Linux. The CMakeLists.txt automatically fetches JUCE and CLAP.  

### Build Steps  

1. Clone the repository  

2. Open a terminal in the root folder and run:  
`cmake -B build -DCMAKE_BUILD_TYPE=Release`  
And then compile the CLAP release target:  
`cmake --build build --config Release --target Maple_CLAP`  

3. Locate & Install the CLAP Plugin  
The finished CLAP binary will be located at `build/Maple_artefacts/Release/CLAP/Maple.clap`  
Copy `Maple.clap` into your local CLAP folder so your DAW can detect it:  
`~/.clap` 


## Changelog  
MAPLE v1.1.5 (December 5, 2026)  
-Added Windows CLAP build to installer, alongside VST3  
-Added Linux CLAP build  
-Added Input/Output control inverse linking with Shift + Drag  
-Hardened DSP against NaNs  

MAPLE v1.1.5 (November 29, 2026)  
-Updated internal gain staging for more appropriate saturation levels in mastering  
-Added a preset manager  
-Minor graphical bug fixes  

MAPLE V1.10 (November 22, 2026)  
-Updated font rendering in preparation for cross-platform support  

MAPLE V1.00 (November 18th, 2026)  
-Released  
