#include <SPI.h>
#include <SD.h>
#include <Adafruit_VS1053.h>


// VS1053 pins
#define RESET 9
#define CS    10
#define DCS   8
#define DREQ  3
#define CARDCS 4  // SD card CS


Adafruit_VS1053_FilePlayer musicPlayer(RESET, CS, DCS, DREQ, CARDCS);


bool isRecording = false;
File recordingFile;


// Auto-numbered recording filename
char lastRecording[15] = "RECORD00.OGG";


void setup() {
  Serial.begin(115200);
  while (!Serial);


  Serial.println("VS1053B OGG Recorder & Player");
  Serial.println("Commands: r=start recording, s=stop, p=play last, l=list SD files");


  // Initialize VS1053
  if (!musicPlayer.begin()) {
    Serial.println("Couldn't find VS1053");
    while (1);
  }


  musicPlayer.sineTest(0x44, 100);  // short beep test


  // Initialize SD card
  if (!SD.begin(CARDCS)) {
    Serial.println("SD initialization failed!");
    while (1);
  }


  musicPlayer.setVolume(20, 20);


  // Load OGG recording plugin
  char pluginFile[] = "/v44k1q05.img";
  if (!musicPlayer.prepareRecordOgg(pluginFile)) {
    Serial.println("Couldn't load OGG plugin!");
    while (1);
  }
}


void loop() {
  if (Serial.available()) {
    char cmd = Serial.read();


    // Start recording
    if (cmd == 'r' && !isRecording) {
      Serial.println("Starting recording...");


      // Auto-number filename
      for (uint8_t i = 0; i < 100; i++) {
        lastRecording[6] = '0' + i / 10;
        lastRecording[7] = '0' + i % 10;
        if (!SD.exists(lastRecording)) break;
      }


      // Open file
      recordingFile = SD.open(lastRecording, FILE_WRITE);
      if (!recordingFile) {
        Serial.println("Failed to open file for recording");
        return;
      }


      // Start OGG recording
      musicPlayer.startRecordOgg(true); // mic input
      isRecording = true;
      Serial.print("Recording to "); Serial.println(lastRecording);
    }


    // Stop recording or playback
    if (cmd == 's') {
      if (isRecording) {
        Serial.println("Stopping recording...");
        musicPlayer.stopRecordOgg();
        recordingFile.close();
        isRecording = false;
        Serial.println("Recording saved");


        // Reset VS1053 for clean playback
        musicPlayer.reset();
        musicPlayer.setVolume(20, 20);
        Serial.println("VS1053 reset for playback");
      } else {
        Serial.println("Stopping playback...");
        musicPlayer.stopPlaying();
      }
    }


    // Play last recorded OGG
    if (cmd == 'p') {
      if (isRecording) {
        Serial.println("Cannot play while recording. Stop recording first.");
        return;
      }


      Serial.print("Playing "); Serial.println(lastRecording);


      if (!musicPlayer.startPlayingFile(lastRecording)) {
        Serial.println("Failed to start playback");
      } else {
        // Feed VS1053 until playback finishes
        while (musicPlayer.playingMusic) {
          musicPlayer.feedBuffer();
          delay(10);
        }
        Serial.println("Playback finished");
      }
    }


    // List SD files
    if (cmd == 'l') {
      listSDFiles();
    }
  }


  // Feed recorded OGG words to SD while recording
  if (isRecording) feedRecordingData();
}


// Feed recorded OGG words to SD
void feedRecordingData() {
  while (musicPlayer.recordedWordsWaiting()) {
    uint16_t w = musicPlayer.recordedReadWord();
    byte buf[2] = { (byte)(w >> 8), (byte)(w & 0xFF) };
    recordingFile.write(buf, 2);
  }
}


// List all files on SD
void listSDFiles() {
  File root = SD.open("/");
  root.rewindDirectory();
  Serial.println("SD card files:");
  File entry;
  while ((entry = root.openNextFile())) {
    Serial.println(entry.name());
    entry.close();
  }
  root.close();
}



