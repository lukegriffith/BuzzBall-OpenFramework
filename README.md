# BuzzBall

> An audio-reactive digital art application with real-time FFT analysis and dynamic movement

![Demo Animation](small.gif)

**Forked from [FrameworkCanvas](https://github.com/lukegriffith/FrameworkCanvas)** - adapted for audio-reactive visual art using openFrameworks and FFT-based sound analysis.

BuzzBall creates a dynamic, lightning-charged sphere that reacts in real-time to audio input, featuring bass-driven teleportation, frequency-based size changes, and smooth adaptive movement with trailing effects.

## ✨ Features

- **Real-Time FFT Analysis**: Uses ofxFft for precise frequency separation (bass/mid/high)
- **Audio-Reactive Movement**: Ball responds dynamically to music with bass-driven jumps and smooth transitions
- **Adaptive Smoothing**: Smart audio responsiveness (75% up, 30% down) for natural movement
- **Lightning Trail Effects**: Audio-reactive trails with branching effects and intensity-based colors
- **Full Canvas Utilization**: Movement spans entire canvas with intelligent margin handling
- **Multiple Audio Sources**: Supports both microphone input and built-in audio file playback
- **Dual-Mode Operation**: Interactive preview mode and automatic video/GIF recording
- **Artist-Friendly Workflow**: Simple `make` commands with preset formats for social media

## 🎵 Audio Technology

### FFT-Based Analysis
- **Real-time frequency analysis** using ofxFft library with Hamming windowing
- **Frequency band separation**: Bass (0-2.75kHz), Mid (2.75-11kHz), High (11-22kHz)
- **High sensitivity gain factors**: 10x amplification for responsive visual feedback
- **Smoothed spectral data** with decay rates for natural movement transitions

### Adaptive Responsiveness
- **Dual-factor smoothing**: Gentle increases (75%), rapid decreases (30%)
- **Fast audio stopping response**: 70% decay rate when audio input drops
- **Per-channel adaptive smoothing**: Independent smoothing for each frequency band
- **Audio input flexibility**: Works with microphone, line input, or built-in sample playback

## 🚀 Quick Start

```bash
# Clone the project
git clone <your-repo>
cd BuzzBall

# Interactive mode - see BuzzBall react to your microphone or music
make run

# Create a video recording of the audio-reactive animation
make art

# Create an animated GIF for sharing
make gif

# Quick social media presets
make instagram # 1080x1080 Instagram post
make gif-web   # 800x600 optimized GIF  
make 4k        # 3840x2160 high quality video
```

## 🎨 Usage

### Basic Commands

```bash
make           # Build interactive .app
make run       # Build and run interactive app with audio input
make video     # Record MP4 video with audio-reactive animation
make gif       # Create animated GIF of the audio performance
make art       # Alias for 'make video'
```

### Audio-Reactive Behavior

**Bass Response:**
- **Teleportation**: Strong bass hits cause dramatic position jumps across canvas
- **Intensity scaling**: Bass level determines jump distance (250px to full canvas)
- **Size expansion**: Bass frequencies drive dramatic size increases (25x multiplier)

**Mid-Frequency Response:**
- **Guided movement**: Synths and vocals create smooth directional movement
- **Orbital effects**: Circular motion patterns with frequency-based radius
- **Moderate pulses**: 12x size multiplier for mid-range content

**High-Frequency Response:**
- **Tremor effects**: Hi-hats and cymbals create rapid position oscillations
- **Fine details**: 8x size multiplier for sparkle and shimmer effects
- **Lightning branches**: High-energy content triggers aggressive trail branching

### Media Presets

**Instagram Optimized:**
```bash
make instagram         # 1080x1080 feed post
make instagram-story   # 1080x1920 stories & reels
make instagram-reel    # 1080x1920 reel format  
make instagram-portrait # 1080x1350 portrait post
```

**Video (MP4):**
```bash
make hd        # 1920x1080 @ 30fps - standard HD
make 4k        # 3840x2160 @ 30fps - ultra HD
make square    # 1080x1080 @ 30fps - social media
make portrait  # 1080x1920 @ 30fps - mobile/stories
```

**GIF (Web Optimized):**
```bash
make gif-small           # 400x400 @ 15fps - minimal file size
make gif-web             # 800x600 @ 20fps - web sharing
make gif-square          # 500x500 @ 24fps - social ready
make gif-instagram-feed  # 1080x1080 @ 24fps - Instagram optimized
```

## 🛠️ Requirements

- **openFrameworks 0.12.1+** - [Download here](https://openframeworks.cc/download/)
- **ofxFft addon** - FFT analysis library (included in addons.make)
- **Xcode Command Line Tools** - `xcode-select --install`
- **FFmpeg** - `brew install ffmpeg` (for video generation)
- **Audio input device** - Microphone or line input (optional - works with built-in sample)

## 📁 Project Structure

```
BuzzBall/
├── src/
│   ├── ofApp.h          # Audio-reactive application header with FFT integration
│   ├── ofApp.cpp        # BuzzBall logic with frequency analysis and movement
│   └── main.cpp         # Entry point
├── bin/data/
│   └── edm-horn.mp3     # Built-in audio sample for testing
├── config.make          # Project configuration with FMOD support
├── addons.make          # ofxFft addon configuration
├── Makefile            # Build system with media generation
└── README.md           # This file
```

## 🎵 Audio Implementation Details

### FFT Configuration
```cpp
bufferSize = 512;          // Audio samples per FFT analysis
sampleRate = 44100;        // Standard audio sample rate
windowType = HAMMING;      // Windowing for frequency analysis
```

### Frequency Band Processing
```cpp
// Bass: 0-2.75kHz (kick drums, bass instruments)
bassLevel = fftMagSmooth[0 to numBins/8] * 1500.0 gain

// Mid: 2.75-11kHz (vocals, synths, most musical content)  
midLevel = fftMagSmooth[numBins/8 to numBins/2] * 1200.0 gain

// High: 11-22kHz (cymbals, hi-hats, harmonics)
highLevel = fftMagSmooth[numBins/2 to numBins] * 1000.0 gain
```

### Movement Algorithms
- **Bass-driven teleportation** with intensity-based distance calculation
- **Mid-frequency orbital movement** with dynamic radius scaling
- **High-frequency tremor effects** with damped oscillation
- **Smooth interpolation** using ofLerp with adaptive speed control
- **Canvas boundary management** with intelligent margin handling

## 🎯 Interactive Features

- **Real-time audio visualization**: See frequency bands and audio levels in debug display
- **Multiple input sources**: Microphone input and built-in sample playback
- **Live performance recording**: Press 'r' to start recording during live performance
- **Audio input monitoring**: Real-time display of input levels and FFT analysis
- **Graceful audio handling**: Works without microphone, uses built-in sample

## 🧹 Cleanup Commands

```bash
make clean-frames    # Remove temporary frame files
make clean-video     # Remove generated MP4s
make clean-gif       # Remove generated GIF files  
make clean-all       # Clean everything (build + frames + videos + gifs)
```

## 🔧 Advanced Configuration

### Audio Settings
Edit the audio parameters in `src/ofApp.cpp`:

```cpp
// Sensitivity adjustments
bassLevel *= 1500.0;  // Bass gain factor
midLevel *= 1200.0;   // Mid gain factor  
highLevel *= 1000.0;  // High gain factor

// Smoothing parameters
upSmoothFactor = 0.75f;   // Response when audio increases
downSmoothFactor = 0.3f;  // Response when audio decreases
```

### Movement Customization
```cpp
// Movement parameters
float baseSpeed = 0.016;     // Base movement speed
float maxJumpDistance = 400; // Maximum bass-driven jump distance
float orbitRadius = 40;      // Mid-frequency orbital radius
float tremor = highLevel * oscillationAmount * 2.0; // High-freq tremor
```

## 🎨 Customization

Replace or extend the audio-reactive behavior in `src/ofApp.cpp`:

```cpp
void ofApp::update(){
    // Your custom FFT analysis here
    // Access frequency data: fftMagSmooth[i]
    // Audio levels: bassLevel, midLevel, highLevel
    
    // Your custom movement algorithms
    // Current position: ballPos
    // Target position: targetPos
}

void ofApp::draw(){
    // Your custom visual effects
    // Audio energy: audioEnergy
    // Smoothed levels: bassLevelSmooth, etc.
}
```

## 🤝 Contributing

This audio-reactive art project is designed for experimentation and extension. Feel free to:

- Add new frequency analysis techniques
- Implement different movement algorithms  
- Create custom visual effects and trail systems
- Integrate additional audio input sources
- Extend the FFT analysis with spectral features

## 📄 License

This project is open source and available under the MIT License.

## 🙏 Credits

**Forked from:** [FrameworkCanvas](https://github.com/lukegriffith/FrameworkCanvas) - openFrameworks digital art template

**Built with:**
- [openFrameworks](https://openframeworks.cc/) - Creative coding toolkit
- [ofxFft](https://github.com/kylemcdonald/ofxFft) - FFT analysis addon by Kyle McDonald
- [FFmpeg](https://ffmpeg.org/) - Video encoding
- Built-in sample: "edm-horn.mp3" for testing and demonstration

**Audio Technology:**
- Real-time FFT analysis with Hamming windowing
- Adaptive smoothing algorithms for natural audio response
- Multi-band frequency separation and analysis
- FMOD integration for enhanced audio device compatibility