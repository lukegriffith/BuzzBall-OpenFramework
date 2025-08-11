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
	} else {
		isRecording = false;
		ofSetFrameRate(60);
		cout << "Interactive app mode" << endl;
	}
	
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

    // Audio input setup - make completely optional
    cout << "Attempting to setup audio input..." << endl;
    
    // Check if any input devices are available first
    vector<ofSoundDevice> devices = soundStream.getDeviceList();
    bool hasInputDevice = false;
    for(auto& device : devices) {
        if(device.inputChannels > 0) {
            hasInputDevice = true;
            break;
        }
    }
    
    if (hasInputDevice) {
        ofSoundStreamSettings streamSettings;
        streamSettings.setInListener(this);
        streamSettings.numInputChannels  = 1;
        streamSettings.numOutputChannels = 0;
        streamSettings.sampleRate        = sampleRate;
        streamSettings.bufferSize        = bufferSize;
        streamSettings.numBuffers        = 4;
        
        if (soundStream.setup(streamSettings)) {
            cout << "Audio input setup successful - will use real-time FFT analysis" << endl;
        } else {
            cout << "Audio input setup failed - will work without microphone" << endl;
        }
    } else {
        cout << "No audio input devices found - will work without microphone" << endl;
    }

    // Create FFT instance
    fft = ofxFft::create(bufferSize, OF_FFT_WINDOW_HAMMING);
    audioInput.assign(bufferSize,     0.0f);
    fftMag.assign(fft->getBinSize(),   0.0f);
    fftMagSmooth.assign(fft->getBinSize(), 0.0f);
    fftDecayRate = 0.96f;

    // Initialize levels
    currentVolume = bassLevel = midLevel = highLevel = audioEnergy = 0.0f;
    bassLevelSmooth = midLevelSmooth = highLevelSmooth = audioEnergySmooth = 0.0f;

    // Load & play sample
    synth.load("edm-horn.mp3");
    synth.setVolume(1.0f);
    synth.setLoop(true);
    synth.play();
}

//--------------------------------------------------------------
void ofApp::update(){
	if (isRecording && frameCount >= totalFrames) {
		ofExit();
	}
	
	// Perform FFT analysis on incoming audio
	if (audioInput.size() > 0 && fft != nullptr) {
		// Process audio through FFT
		fft->setSignal(&audioInput[0]);
		
		// Get magnitude spectrum directly from FFT
		float* curFft = fft->getAmplitude();
		for (int i = 0; i < fft->getBinSize(); i++) {
			// Smooth the FFT data
			fftMagSmooth[i] *= fftDecayRate;
			if (fftMagSmooth[i] < curFft[i]) {
				fftMagSmooth[i] = curFft[i];
			}
			fftMag[i] = curFft[i];
		}
		
		// Calculate frequency band levels from FFT
		int numBins = fft->getBinSize();
		int bassEnd = numBins / 8;        // 0-2.75kHz (assuming 44.1kHz sample rate)
		int midEnd = numBins / 2;         // 2.75-11kHz
		                                  // 11-22kHz for highs
		
		bassLevel = 0;
		for (int i = 0; i < bassEnd; i++) {
			bassLevel += fftMagSmooth[i];
		}
		bassLevel /= bassEnd;
		bassLevel = ofClamp(bassLevel * 1500.0, 0.0, 1.0);  // 10x higher gain
		
		midLevel = 0;
		for (int i = bassEnd; i < midEnd; i++) {
			midLevel += fftMagSmooth[i];
		}
		midLevel /= (midEnd - bassEnd);
		midLevel = ofClamp(midLevel * 1200.0, 0.0, 1.0);   // 10x higher gain
		
		highLevel = 0;
		for (int i = midEnd; i < numBins; i++) {
			highLevel += fftMagSmooth[i];
		}
		highLevel /= (numBins - midEnd);
		highLevel = ofClamp(highLevel * 1000.0, 0.0, 1.0);  // 10x higher gain
		
		// Calculate overall volume with extremely high sensitivity
		currentVolume = 0;
		for (int i = 0; i < audioInput.size(); i++) {
			currentVolume += abs(audioInput[i]);
		}
		currentVolume /= audioInput.size();
		currentVolume = ofClamp(currentVolume * 5000.0, 0.0, 1.0);  // 10x higher gain
		
		// Overall energy from frequency analysis
		audioEnergy = bassLevel * 0.5 + midLevel * 0.3 + highLevel * 0.2;
		audioEnergy = ofClamp(audioEnergy, 0.0, 1.0);
		
		// Adaptive smoothing - gentle when increasing, rapid when decreasing
		float upSmoothFactor = 0.75f;   // Moderate smoothing when increasing
		float downSmoothFactor = 0.3f;  // Rapid response when decreasing
		
		// Apply adaptive smoothing to each channel
		float bassSmoothFactor = (bassLevel > bassLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float midSmoothFactor = (midLevel > midLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float highSmoothFactor = (highLevel > highLevelSmooth) ? upSmoothFactor : downSmoothFactor;
		float energySmoothFactor = (audioEnergy > audioEnergySmooth) ? upSmoothFactor : downSmoothFactor;
		
		bassLevelSmooth = bassLevelSmooth * bassSmoothFactor + bassLevel * (1.0f - bassSmoothFactor);
		midLevelSmooth = midLevelSmooth * midSmoothFactor + midLevel * (1.0f - midSmoothFactor);
		highLevelSmooth = highLevelSmooth * highSmoothFactor + highLevel * (1.0f - highSmoothFactor);
		audioEnergySmooth = audioEnergySmooth * energySmoothFactor + audioEnergy * (1.0f - energySmoothFactor);
	} else {
		// No audio input - reset all levels
		bassLevel = midLevel = highLevel = currentVolume = audioEnergy = 0;
		
		// Rapid decay when no audio input - much more responsive
		bassLevelSmooth *= 0.7f;  // Fast decay
		midLevelSmooth *= 0.7f;   // Fast decay
		highLevelSmooth *= 0.7f;  // Fast decay
		audioEnergySmooth *= 0.7f; // Fast decay
		
		// Decay the FFT smoothing buffers
		for (int i = 0; i < fftMagSmooth.size(); i++) {
			fftMagSmooth[i] *= fftDecayRate;
		}
	}
	// FFT-based reactive movement system - using smoothed values for less erratic behavior
	if (audioEnergySmooth > 0.001) {  // Use smoothed energy
		// Bass-driven major movements (kick drums, bass drops)
		if (bassLevelSmooth > 0.05) {     // Use smoothed bass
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
}


