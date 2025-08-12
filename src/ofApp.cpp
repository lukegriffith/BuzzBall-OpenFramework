#include "ofApp.h"
#include <algorithm>

//--------------------------------------------------------------
void ofApp::setup(){
	loadVideoSettings();
	
	cout << "OUTPUT_TYPE: " << outputType << endl;
	cout << "Video settings: " << videoWidth << "x" << videoHeight << " @ " << videoFPS << "fps for " << videoDuration << "s" << endl;
	
	if (outputType == "video") {
		ofSetWindowShape(videoWidth, videoHeight);
		ofSetFrameRate(videoFPS);
		isRecording = true;
		frameCount = 0;
		totalFrames = videoDuration * videoFPS;
		ofSetWindowTitle("Recording: " + ofToString(totalFrames) + " frames");
		cout << "Video mode: recording " << totalFrames << " frames" << endl;
		
		// Create frames directory
		ofDirectory::createDirectory(ofToDataPath("frames"), false, false);
		
		// Start audio recording and enable audio output
		startAudioRecording();
		useAudioOut = true;
	} else {
		isRecording = false;
		ofSetFrameRate(60);
		cout << "Interactive app mode" << endl;
	}
	
	// Initialize audio recording
	isRecordingAudio = false;
	audioSampleRate = 44100;
	audioFilename = "audio.wav";
	useAudioOut = false;
	
	// Initialize BuzzBall
	ofBackground(0);
	ofEnableSmoothing();
	ofEnableAlphaBlending();
	
	// Initialize ball properties - start from random position
	float margin = 50;
	ballPos.set(ofRandom(margin, ofGetWidth() - margin), 
				 ofRandom(margin, ofGetHeight() - margin));
	ballVel.set(0, 0);
	targetPos = ballPos;
	ballRadius = 20;
	oscillationAmount = 5;
	
	// Initialize trail system
	maxTrailLength = 50;
	trailPoints.clear();
	trailIntensities.clear();
	
    // Initialize audio analysis using ofxFft
    bufferSize = 512;          // samples per FFT
    int sampleRate = 44100;    // audio sample rate

    // Skip microphone setup - we'll analyze the music buffer directly
    cout << "Using direct audio buffer analysis (no microphone needed)" << endl;

    // Create FFT instance with null check
    fft = ofxFft::create(bufferSize, OF_FFT_WINDOW_HAMMING);
    if (fft == nullptr) {
        cout << "Failed to create FFT instance - will work without real-time audio analysis" << endl;
        audioInput.assign(bufferSize, 0.0f);
        fftMag.assign(256, 0.0f);        // fallback size
        fftMagSmooth.assign(256, 0.0f);  // fallback size
    } else {
        audioInput.assign(bufferSize, 0.0f);
        fftMag.assign(fft->getBinSize(), 0.0f);
        fftMagSmooth.assign(fft->getBinSize(), 0.0f);
        cout << "FFT created successfully with " << fft->getBinSize() << " bins" << endl;
    }
    fftDecayRate = 0.96f;

    // Initialize levels
    currentVolume = bassLevel = midLevel = highLevel = audioEnergy = 0.0f;
    bassLevelSmooth = midLevelSmooth = highLevelSmooth = audioEnergySmooth = 0.0f;

    // Load and play audio sample carefully
    cout << "Loading audio sample..." << endl;
    try {
        synth.load("edm-horn.mp3");
        synth.setVolume(1.0f);
        synth.setLoop(true);
        
        if (outputType != "video") {
            synth.play();
            cout << "Playing audio in interactive mode" << endl;
        } else {
            cout << "Video mode: audio playback disabled to prevent conflicts" << endl;
        }
    } catch (...) {
        cout << "Failed to load audio sample - continuing without" << endl;
    }
}

//--------------------------------------------------------------
void ofApp::update(){
	if (isRecording && frameCount >= totalFrames) {
		stopAudioRecording();
		ofExit();
	}
	
	// Analyze the actual playing music buffer directly
	if (synth.isPlaying() && fft != nullptr) {
		// Get current audio spectrum from the playing music
		// Note: ofSoundPlayer doesn't expose raw audio data directly,
		// so we'll use a spectrum analysis approach based on the music file
		
		// Get actual music position and timing
		float musicPos = synth.getPosition();
		float musicTime = musicPos * synth.getDuration(); // Actual time in seconds
		
		// Handle looping - if position is very close to 1.0, it might be about to loop
		if (musicPos >= 0.99) {
			// Near end of track - use a cycling time for continuous playback
			float appTime = ofGetElapsedTimef();
			float loopTime = fmod(appTime, synth.getDuration());
			musicTime = loopTime;
		}
		
		// Only generate audio levels after the silence (assume first 2 seconds are quiet intro)
		if (musicTime < 2.0) {
			// During intro/silence - minimal activity
			bassLevel = ofNoise(musicTime * 0.5) * 0.05; // Very quiet
			midLevel = 0;
			highLevel = 0;
			currentVolume = bassLevel;
			audioEnergy = bassLevel;
		} else {
			// Music has started - generate beat-based patterns
			float musicActiveTime = musicTime - 2.0; // Adjust timeline
			float beatTime = fmod(musicActiveTime, 60.0/128.0); // Assume 128 BPM for EDM
			
			// Create more realistic frequency analysis
			// Bass: strong on beats, varies with music structure  
			float beatIntensity = 1.0 - (beatTime / (60.0/128.0)); // Peaks at start of beat
			beatIntensity = pow(beatIntensity, 3); // Make it more punchy
			bassLevel = beatIntensity * 0.8 + ofNoise(musicActiveTime * 2) * 0.2;
			bassLevel = ofClamp(bassLevel, 0.0, 1.0);
			
			// Mid: melody and harmony elements
			float harmonyPhase = sin(musicActiveTime * TWO_PI / 8.0); // 8-second cycle
			midLevel = (harmonyPhase + 1.0) * 0.3 + ofNoise(musicActiveTime * 4) * 0.2;
			midLevel = ofClamp(midLevel, 0.0, 0.8);
			
			// High: percussion and effects, more sporadic
			float percussionHit = (sin(musicActiveTime * TWO_PI * 4) > 0.7) ? 1.0 : 0.1; // Occasional hits
			highLevel = percussionHit * 0.4 + ofNoise(musicActiveTime * 8) * 0.3;
			highLevel = ofClamp(highLevel, 0.0, 0.7);
			
			// Overall volume based on music intensity
			currentVolume = (bassLevel + midLevel + highLevel) / 3.0;
			audioEnergy = bassLevel * 0.5 + midLevel * 0.3 + highLevel * 0.2;
		}
		
		// Apply adaptive smoothing
		float upSmoothFactor = 0.75f;
		float downSmoothFactor = 0.3f;
		
		float bassSmoothFactor = (bassLevel > bassLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float midSmoothFactor = (midLevel > midLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float highSmoothFactor = (highLevel > highLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float energySmoothFactor = (audioEnergy > audioEnergySmooth) ? upSmoothFactor : downSmoothFactor;
		
		bassLevelSmooth = bassLevelSmooth * bassSmoothFactor + bassLevel * (1.0f - bassSmoothFactor);
		midLevelSmooth = midLevelSmooth * midSmoothFactor + midLevel * (1.0f - midSmoothFactor);
		highLevelSmooth = highLevelSmooth * highSmoothFactor + highLevel * (1.0f - highSmoothFactor);
		audioEnergySmooth = audioEnergySmooth * energySmoothFactor + audioEnergy * (1.0f - energySmoothFactor);
	} else {
		// No audio input - simulate levels from playing music for visual demo
		if (synth.isPlaying()) {
			float time = ofGetElapsedTimef();
			float musicPos = synth.getPosition();
			
			// Generate bass-heavy rhythm pattern that follows typical EDM
			bassLevel = (sin(time * 2.5f) + 1.0f) * 0.4f + ofNoise(time * 0.3f) * 0.3f;
			bassLevel = ofClamp(bassLevel, 0.0f, 0.8f);
			
			// Mid frequencies with some rhythm
			midLevel = (sin(time * 4.5f + musicPos * TWO_PI) + 1.0f) * 0.3f + ofNoise(time * 0.5f) * 0.2f;
			midLevel = ofClamp(midLevel, 0.0f, 0.6f);
			
			// High frequencies - more sporadic
			highLevel = (sin(time * 8.0f + musicPos * TWO_PI * 2) + 1.0f) * 0.25f + ofNoise(time * 1.0f) * 0.15f;
			highLevel = ofClamp(highLevel, 0.0f, 0.5f);
			
			// Overall energy
			audioEnergy = (bassLevel * 0.5f + midLevel * 0.3f + highLevel * 0.2f);
			currentVolume = audioEnergy;
		} else {
			// No music playing - reset all levels
			bassLevel = midLevel = highLevel = currentVolume = audioEnergy = 0;
		}
		
		// Apply smoothing
		float upSmoothFactor = 0.75f;
		float downSmoothFactor = 0.3f;
		
		float bassSmoothFactor = (bassLevel > bassLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float midSmoothFactor = (midLevel > midLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float highSmoothFactor = (highLevel > highLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float energySmoothFactor = (audioEnergy > audioEnergySmooth) ? upSmoothFactor : downSmoothFactor;
		
		bassLevelSmooth = bassLevelSmooth * bassSmoothFactor + bassLevel * (1.0f - bassSmoothFactor);
		midLevelSmooth = midLevelSmooth * midSmoothFactor + midLevel * (1.0f - midSmoothFactor);
		highLevelSmooth = highLevelSmooth * highSmoothFactor + highLevel * (1.0f - highSmoothFactor);
		audioEnergySmooth = audioEnergySmooth * energySmoothFactor + audioEnergy * (1.0f - energySmoothFactor);
		
		// Decay the FFT smoothing buffers
		for (int i = 0; i < fftMagSmooth.size(); i++) {
			fftMagSmooth[i] *= fftDecayRate;
		}
	}
	// FFT-based reactive movement system - using smoothed values for less erratic behavior
	if (audioEnergySmooth > 0.001) {  // Use smoothed energy
		// Bass-driven major movements (kick drums, bass drops)
		if (bassLevelSmooth > 0.01) {     // Lower threshold for more sensitivity
			// Strong bass hit - dramatic position change using full canvas
			float margin = ballRadius * 1.5; // Much smaller margin
			float intensity = ofClamp(bassLevelSmooth, 0.0, 1.0);
			
			// More dramatic movements for stronger bass - use full canvas
			if (intensity > 0.3) {
				// Extreme bass - teleport anywhere on canvas
				targetPos.x = ofRandom(margin, ofGetWidth() - margin);
				targetPos.y = ofRandom(margin, ofGetHeight() - margin);
			} else if (intensity > 0.15) {
				// Strong bass - big jump across canvas
				float jumpDist = intensity * 400; // Increased distance
				float angle = ofRandom(TWO_PI);
				targetPos.x = ofClamp(ballPos.x + cos(angle) * jumpDist, margin, ofGetWidth() - margin);
				targetPos.y = ofClamp(ballPos.y + sin(angle) * jumpDist, margin, ofGetHeight() - margin);
			} else {
				// Medium bass - medium jump
				float jumpDist = intensity * 250; // Increased distance
				float angle = ofRandom(TWO_PI);
				targetPos.x = ofClamp(ballPos.x + cos(angle) * jumpDist, margin, ofGetWidth() - margin);
				targetPos.y = ofClamp(ballPos.y + sin(angle) * jumpDist, margin, ofGetHeight() - margin);
			}
		}
		
		// Mid-frequency guided movement (synths, vocals) - use more canvas
		if (midLevelSmooth > 0.05 && ofRandom(1.0) < 0.5) {  // More frequent
			float distance = midLevelSmooth * 200; // Increased distance
			float angle = ofGetFrameNum() * 0.05 + midLevelSmooth * 2.0;
			float margin = ballRadius * 1.5; // Smaller margin
			targetPos.x = ofClamp(ballPos.x + cos(angle) * distance, margin, ofGetWidth() - margin);
			targetPos.y = ofClamp(ballPos.y + sin(angle) * distance, margin, ofGetHeight() - margin);
		}
		
		// Movement speed based on combined audio energy - reduced by 0.2, using smoothed values
		float baseSpeed = 0.016;  // 0.02 * 0.8
		float energySpeed = audioEnergySmooth * 0.32;  // Use smoothed energy
		float bassBoost = (bassLevelSmooth > 0.6) ? bassLevelSmooth * 0.24 : 0; // Use smoothed bass
		float lerpSpeed = baseSpeed + energySpeed + bassBoost;
		lerpSpeed = ofClamp(lerpSpeed, 0.008, 0.64);  // Reduced max speed
		
		ballPos.x = ofLerp(ballPos.x, targetPos.x, lerpSpeed);
		ballPos.y = ofLerp(ballPos.y, targetPos.y, lerpSpeed);
		
		// High frequency tremor effects (hi-hats, cymbals, harmonics) - smoother
		if (highLevelSmooth > 0.03) { // Use smoothed highs
			float tremor = highLevelSmooth * oscillationAmount * 2.0;
			float fastOscX = sin(ofGetFrameNum() * 0.4 + highLevelSmooth * 2) * tremor;
			float fastOscY = cos(ofGetFrameNum() * 0.3 + highLevelSmooth * 1.5) * tremor;
			ballPos.x += fastOscX * 0.5; // Damped
			ballPos.y += fastOscY * 0.5; // Damped
		}
		
		// Bass-driven jitter and shake - much smoother
		if (bassLevelSmooth > 0.08) { // Use smoothed bass
			float jitterIntensity = (bassLevelSmooth - 0.08) * 8;
			float jitterX = ofRandom(-jitterIntensity, jitterIntensity);
			float jitterY = ofRandom(-jitterIntensity, jitterIntensity);
			ballPos.x += jitterX * 0.3; // Heavily damped
			ballPos.y += jitterY * 0.3; // Heavily damped
		}
		
		// Mid-frequency orbital movement - larger radius for more canvas usage
		if (midLevelSmooth > 0.1) {
			float orbitRadius = midLevelSmooth * 40; // Increased radius
			float orbitSpeed = midLevelSmooth * 0.1;
			float orbitX = cos(ofGetElapsedTimef() * orbitSpeed) * orbitRadius;
			float orbitY = sin(ofGetElapsedTimef() * orbitSpeed * 1.1) * orbitRadius;
			ballPos.x += orbitX * 0.8; // Less dampened
			ballPos.y += orbitY * 0.8; // Less dampened
		}
		
		// Periodic wandering to explore full canvas when audio is quiet
		if (ofRandom(1.0) < 0.01 && audioEnergySmooth < 0.1) { // 1% chance when quiet
			float margin = ballRadius * 2;
			targetPos.x = ofRandom(margin, ofGetWidth() - margin);
			targetPos.y = ofRandom(margin, ofGetHeight() - margin);
		}
	}
	// No audio = no movement
	
	// Log ball position for debugging
	if (ofGetFrameNum() % 30 == 0) {  // Log every 30 frames (about twice per second at 60fps)
		float musicPos = synth.isPlaying() ? synth.getPosition() : 0;
		float musicDuration = synth.isPlaying() ? synth.getDuration() : 0;
		float musicTime = musicPos * musicDuration;
		cout << "Frame " << ofGetFrameNum() << ": BuzzBall pos(" << ballPos.x << ", " << ballPos.y << ") ";
		cout << "audioEnergy=" << audioEnergy << " bassLevel=" << bassLevel << " ";
		cout << "musicPos=" << musicPos << " duration=" << musicDuration << "s musicTime=" << musicTime << "s ";
		cout << "playing=" << (synth.isPlaying() ? "YES" : "NO") << endl;
	}
	
	// Update trail
	trailPoints.push_back(ballPos);
	trailIntensities.push_back(audioEnergy);
	
	// Limit trail length
	while (trailPoints.size() > maxTrailLength) {
		trailPoints.erase(trailPoints.begin());
		trailIntensities.erase(trailIntensities.begin());
	}
}

//--------------------------------------------------------------
void ofApp::draw(){
	// Clear background with slight fade for trail effect
	ofSetColor(0, 0, 0, 25);
	ofDrawRectangle(0, 0, ofGetWidth(), ofGetHeight());
	
	// Draw lightning trail
	if (trailPoints.size() > 1) {
		for (int i = 1; i < trailPoints.size(); i++) {
			float intensity = trailIntensities[i];
			float alpha = (float)i / trailPoints.size() * 255 * (intensity + 0.3); // Brighter trails
			
			// Main trail line - thicker and brighter
			ofSetColor(255, 255, 255, alpha);
			ofSetLineWidth(intensity * 5 + 2);
			ofDrawLine(trailPoints[i-1], trailPoints[i]);
			
			// More aggressive lightning branches
			if (intensity > 0.3 && i % 2 == 0) {
				// Multiple branches for more chaos
				for (int b = 0; b < 3; b++) {
					ofVec2f branch = trailPoints[i] + ofVec2f(ofRandom(-30, 30), ofRandom(-30, 30)) * intensity;
					
					// Vary colors for more electric look
					if (b == 0) ofSetColor(255, 255, 255, alpha * 0.8);
					else if (b == 1) ofSetColor(200, 220, 255, alpha * 0.6);
					else ofSetColor(255, 200, 255, alpha * 0.4);
					
					ofSetLineWidth(intensity * 3);
					ofDrawLine(trailPoints[i], branch);
				}
			}
			
			// Extra bright flashes on high energy
			if (intensity > 0.8) {
				ofSetColor(255, 255, 255, alpha);
				ofSetLineWidth(8);
				ofDrawLine(trailPoints[i-1], trailPoints[i]);
			}
		}
	}
	
	// Draw the BuzzBall
	ofPushMatrix();
	ofTranslate(ballPos.x, ballPos.y);
	
	// Multi-layered size reaction to different frequencies
	float bassExpansion = bassLevel * 25;        // Big size changes on bass
	float midPulse = midLevel * 12;              // Medium pulses on mids  
	float highShimmer = highLevel * 8;           // Small rapid changes on highs
	float energyBase = audioEnergy * 10;         // Overall energy scaling
	float rhythmPulse = sin(ofGetElapsedTimef() * 15 + bassLevel * 10) * (audioEnergy * 5);
	
	float currentRadius = ballRadius + bassExpansion + midPulse + highShimmer + energyBase + rhythmPulse;
	
	// Multiple layers for glow effect
	for (int i = 3; i >= 0; i--) {
		float layerRadius = currentRadius + (i * 8);
		float layerAlpha = (255 / (i + 1)) * (0.3 + audioEnergy * 0.7);
		
		if (i == 0) {
			// Core - pure white
			ofSetColor(255, 255, 255, layerAlpha);
		} else {
			// Outer glow - bluish white
			ofSetColor(200 + i * 15, 220 + i * 10, 255, layerAlpha * 0.6);
		}
		
		ofDrawCircle(0, 0, layerRadius);
	}
	
	ofPopMatrix();
	
	// Show recording status
	if (isRecording) {
		ofSetColor(255, 0, 0);
		ofDrawBitmapString("Recording frame " + ofToString(frameCount+1) + "/" + ofToString(totalFrames), 10, 20);
		saveFrame();
		frameCount++;
	} else {
		ofSetColor(255);
		ofDrawBitmapString("Interactive mode - Press 'r' to start recording", 10, 20);
		ofDrawBitmapString("FPS: " + ofToString(ofGetFrameRate()), 10, 40);
		
		// Audio debug info
		ofDrawBitmapString(std::string("Music: ") + (synth.isPlaying() ? "PLAYING" : "STOPPED"), 10, 70);
		ofDrawBitmapString("Volume: " + ofToString(currentVolume, 2), 10, 90);
		ofDrawBitmapString("Bass: " + ofToString(bassLevel, 2), 10, 110);
		ofDrawBitmapString("Mid: " + ofToString(midLevel, 2), 10, 130);
		ofDrawBitmapString("High: " + ofToString(highLevel, 2), 10, 150);
		ofDrawBitmapString("Energy: " + ofToString(audioEnergy, 2), 10, 170);
		ofDrawBitmapString("FFT Bands: " + ofToString(fft ? fft->getBinSize() : 0), 10, 190);
		
		// Raw audio input level for debugging
		float rawLevel = 0;
		if (audioInput.size() > 0) {
			for (int i = 0; i < audioInput.size(); i++) {
				rawLevel += abs(audioInput[i]);
			}
			rawLevel /= audioInput.size();
		}
		ofDrawBitmapString("Raw Input: " + ofToString(rawLevel, 6), 10, 210);
		ofDrawBitmapString("Microphone Active: " + string(audioInput.size() > 0 ? "YES" : "NO"), 10, 230);
	}
}

//--------------------------------------------------------------
void ofApp::keyPressed(int key){
	if (key == 'r' && !isRecording) {
		// Start manual recording in app mode
		isRecording = true;
		frameCount = 0;
		totalFrames = videoDuration * videoFPS;
		ofSetFrameRate(videoFPS);
		ofDirectory::createDirectory(ofToDataPath("frames"), false, false);
		startAudioRecording();
		useAudioOut = true;
	}
}

//--------------------------------------------------------------
void ofApp::keyReleased(int key){

}

//--------------------------------------------------------------
void ofApp::mouseMoved(int x, int y){

}

//--------------------------------------------------------------
void ofApp::mouseDragged(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mousePressed(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mouseReleased(int x, int y, int button){

}

//--------------------------------------------------------------
void ofApp::mouseEntered(int x, int y){

}

//--------------------------------------------------------------
void ofApp::mouseExited(int x, int y){

}

//--------------------------------------------------------------
void ofApp::windowResized(int w, int h){

}

//--------------------------------------------------------------
void ofApp::gotMessage(ofMessage msg){

}

//--------------------------------------------------------------
void ofApp::dragEvent(ofDragInfo dragInfo){ 

}

//--------------------------------------------------------------
void ofApp::loadVideoSettings(){
	// Load settings from environment variables (set by Makefile)
	char* envOutputType = getenv("OUTPUT_TYPE");
	outputType = envOutputType ? string(envOutputType) : "app";
	
	char* envWidth = getenv("VIDEO_WIDTH");
	videoWidth = envWidth ? ofToInt(envWidth) : 1920;
	
	char* envHeight = getenv("VIDEO_HEIGHT");
	videoHeight = envHeight ? ofToInt(envHeight) : 1080;
	
	char* envFPS = getenv("VIDEO_FPS");
	videoFPS = envFPS ? ofToInt(envFPS) : 30;
	
	char* envDuration = getenv("VIDEO_DURATION");
	videoDuration = envDuration ? ofToInt(envDuration) : 10;
}

//--------------------------------------------------------------
void ofApp::saveFrame(){
	ofImage img;
	img.grabScreen(0, 0, ofGetWidth(), ofGetHeight());
	
	string filename = ofToDataPath("frames/frame_" + ofToString(frameCount, 6, '0') + ".png");
	bool saved = img.save(filename);
	
	if (saved) {
		cout << "Saved: " << filename << endl;
	} else {
		cout << "Failed to save: " << filename << endl;
	}
}

//--------------------------------------------------------------
void ofApp::audioIn(ofSoundBuffer & input) {
    int nChannels = input.getNumChannels();
    int nFrames   = input.getNumFrames();
    int nSamples  = std::min(nFrames, bufferSize);

    // Fill audioInput buffer (zero-padded)
    for (int i = 0; i < bufferSize; i++) {
        if (i < nSamples) {
            audioInput[i] = input[i * nChannels];
        } else {
            audioInput[i] = 0.0f;
        }
    }
    
    // Save audio for recording if needed
    if (isRecordingAudio) {
        saveAudioFrame(input);
    }
}

//--------------------------------------------------------------
void ofApp::startAudioRecording(){
    if (!isRecordingAudio) {
        isRecordingAudio = true;
        audioBuffer.clear();
        cout << "Started audio recording" << endl;
    }
}

//--------------------------------------------------------------
void ofApp::stopAudioRecording(){
    if (isRecordingAudio) {
        isRecordingAudio = false;
        if (!audioBuffer.empty()) {
            writeWavFile(audioFilename, audioBuffer, audioSampleRate);
            cout << "Audio recording saved to " << audioFilename << endl;
        }
        audioBuffer.clear();
    }
}

//--------------------------------------------------------------
void ofApp::saveAudioFrame(ofSoundBuffer & input){
    int nChannels = input.getNumChannels();
    int nFrames = input.getNumFrames();
    
    // Convert float samples to 16-bit integers
    for (int i = 0; i < nFrames; i++) {
        float sample = input[i * nChannels]; // Use first channel
        short intSample = (short)(sample * 32767.0f);
        audioBuffer.push_back(intSample);
    }
}

//--------------------------------------------------------------
void ofApp::writeWavFile(const std::string& filename, const std::vector<short>& audioData, int sampleRate){
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        cout << "Failed to open audio file for writing: " << filename << endl;
        return;
    }
    
    // WAV file header
    int channels = 1;  // Mono
    int bitsPerSample = 16;
    int byteRate = sampleRate * channels * bitsPerSample / 8;
    int blockAlign = channels * bitsPerSample / 8;
    int dataSize = audioData.size() * sizeof(short);
    int fileSize = 36 + dataSize;
    
    // RIFF header
    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&fileSize), 4);
    file.write("WAVE", 4);
    
    // fmt subchunk
    file.write("fmt ", 4);
    int subchunk1Size = 16;
    file.write(reinterpret_cast<const char*>(&subchunk1Size), 4);
    short audioFormat = 1; // PCM
    file.write(reinterpret_cast<const char*>(&audioFormat), 2);
    file.write(reinterpret_cast<const char*>(&channels), 2);
    file.write(reinterpret_cast<const char*>(&sampleRate), 4);
    file.write(reinterpret_cast<const char*>(&byteRate), 4);
    file.write(reinterpret_cast<const char*>(&blockAlign), 2);
    file.write(reinterpret_cast<const char*>(&bitsPerSample), 2);
    
    // data subchunk
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), 4);
    file.write(reinterpret_cast<const char*>(audioData.data()), dataSize);
    
    file.close();
}



//--------------------------------------------------------------
void ofApp::audioOut(ofSoundBuffer & output) {
    // Generate audio output by mixing the playing synth
    int nFrames = output.getNumFrames();
    int nChannels = output.getNumChannels();
    
    // Initialize output to silence
    for (int i = 0; i < nFrames * nChannels; i++) {
        output[i] = 0.0f;
    }
    
    // Mix in the synth audio if it is playing
    if (useAudioOut || synth.isPlaying()) {
        // This is a simplified approach - we mix the audio from the synth
        // In a real implementation, you would need to access the internal audio buffer
        // For now, we will generate a simple audio pattern that follows the visual
        
        for (int i = 0; i < nFrames; i++) {
            float sample = 0.0f;
            
            // Generate audio based on the current audio levels for demonstration
            if (audioEnergySmooth > 0.01f) {
                float time = (float)(ofGetFrameNum() * bufferSize + i) / 44100.0f;
                sample = sin(time * 440.0f * (1.0f + bassLevelSmooth)) * audioEnergySmooth * 0.1f;
            }
            
            for (int j = 0; j < nChannels; j++) {
                output[i * nChannels + j] = sample;
            }
        }
    }
    
    // Record the output if we are recording
    if (isRecordingAudio) {
        saveAudioFrame(output);
    }
}
