#pragma once

#include "ofMain.h"
#include "ofxFft.h"
#include <mutex>
#include <fstream>
#include <vector>
class ofApp : public ofBaseApp{
	public:
		void setup();
		void update();
		void draw();
		
		void keyPressed(int key);
		void keyReleased(int key);
		void mouseMoved(int x, int y);
		void mouseDragged(int x, int y, int button);
		void mousePressed(int x, int y, int button);
		void mouseReleased(int x, int y, int button);
		void mouseEntered(int x, int y);
		void mouseExited(int x, int y);
		void windowResized(int w, int h);
		void dragEvent(ofDragInfo dragInfo);
		void gotMessage(ofMessage msg);
		void audioIn(ofSoundBuffer &input) override;
		void audioOut(ofSoundBuffer &output) override;
		
		
	private:
		// Video recording variables
		bool isRecording;
		int frameCount;
		int totalFrames;
		string outputType;
		int videoWidth, videoHeight, videoFPS, videoDuration;
		int audioSampleRate;
		string audioFilename;
		
		void saveFrame();
		void loadVideoSettings();
		
		// Audio recording
		bool isRecordingAudio;
		std::vector<short> audioBuffer;
		void startAudioRecording();
		void stopAudioRecording();
		void saveAudioFrame(ofSoundBuffer & buffer);
		void writeWavFile(const std::string& filename, const std::vector<short>& audioData, int sampleRate);
		
		// Audio passthrough for recording
		bool useAudioOut;
		
    // BuzzBall variables
    ofSoundPlayer synth;

    // Real audio analysis using ofxFft
    ofSoundStream soundStream;
    int bufferSize;           // Number of audio samples per FFT
    vector<float> audioInput;  // Time-domain audio buffer
    ofxFft* fft;               // FFT processor
    vector<float> fftMag;      // Raw FFT magnitudes
    vector<float> fftMagSmooth;// Smoothed FFT magnitudes
    float fftDecayRate;        // Smoothing decay rate
    float currentVolume;       // Overall audio volume
		
		// Ball properties
		ofVec2f ballPos;
		ofVec2f ballVel;
		ofVec2f targetPos;
		float ballRadius;
		float oscillationAmount;
		
		// Trail system
		vector<ofVec2f> trailPoints;
		vector<float> trailIntensities;
		int maxTrailLength;
		
		// Audio reactive properties
		float audioEnergy;
		float bassLevel;
		float midLevel;
		float highLevel;
		
		// Smoothed audio levels for less erratic movement
		float bassLevelSmooth;
		float midLevelSmooth;
		float highLevelSmooth;
		float audioEnergySmooth;
};
