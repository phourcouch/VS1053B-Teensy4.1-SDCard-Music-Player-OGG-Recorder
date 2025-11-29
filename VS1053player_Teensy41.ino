#include <SPI.h>
#include <SD.h>
#include <Adafruit_VS1053.h>


// VS1053 pins
#define RESET 9
#define CS 10
#define DCS  8
#define DREQ 3
#define CARDCS 4  // SD card CS


Adafruit_VS1053_FilePlayer musicPlayer(RESET, CS, DCS, DREQ, CARDCS);


bool isRecording = false;
File recordingFile;
char lastRecording[15] = "RECORD00.OGG";


void setup() {
  Serial.begin(115200);
  while (!Serial);


  Serial.println("VS1053B OGG Recorder & Player");
  Serial.println("Commands: r=start recording, s=stop, p=play last, l=list SD files");


  if (!musicPlayer.begin()) {
    Serial.println("Couldn't find VS1053");
    while (1);
  }


  musicPlayer.setVolume(20, 20);


  // Initial SD card setup
  if (!SD.begin(CARDCS)) {
    Serial.println("SD initialization failed!");
    while (1);
  } else {
    Serial.println("SD card initialized.");
  }
 
  // Note: The plugin is only loaded once in setup,
  // but must be re-loaded after every VS1053 reset.
  char pluginFile[] = "/v44k1q05.img";
  if (!musicPlayer.prepareRecordOgg(pluginFile)) {
     // This initial load is required to set the chip for the first record.
     // Subsequent loads will happen in loop().
    Serial.println("Initial OGG plugin load successful.");
  }
}


void loop() {
  if (Serial.available()) {
    char cmd = Serial.read();


    // Start recording
    if (cmd == 'r' && !isRecording) {
      Serial.println("Starting recording...");


      // Find the next available file name (e.g., RECORD01.OGG)
      for (uint8_t i = 0; i < 100; i++) {
        lastRecording[6] = '0' + i / 10;
        lastRecording[7] = '0' + i % 10;
        if (!SD.exists(lastRecording)) break;
      }


      // Open file for writing
      recordingFile = SD.open(lastRecording, FILE_WRITE);
      if (!recordingFile) {
        Serial.println("Failed to open file for recording");
        return;
      }


      // ⭐️ CRITICAL FIX 1: Reload the OGG plugin
      // The VS1053 reset in the 's' command wipes this plugin.
      char pluginFile[] = "/v44k1q05.img";
      if (!musicPlayer.prepareRecordOgg(pluginFile)) {
        Serial.println("Couldn't reload OGG plugin for recording!");
        recordingFile.close();
        return;
      }


      // Start VS1053 recording
      musicPlayer.startRecordOgg(true);
      isRecording = true;
     
      // ⭐️ FIX 2: Ensure initial data buffer is flushed
      // to the SD card before the user can stop it.
      delay(50);
      feedRecordingData();


      Serial.print("Recording to "); Serial.println(lastRecording);
    }


    // Stop recording or playback
    if (cmd == 's') {
      if (isRecording) {
        Serial.println("Stopping recording...");


        // 1. Stop recording and close the file
        musicPlayer.stopRecordOgg();
        recordingFile.close();
        isRecording = false;
        Serial.println("Recording saved");


        // 2. Reset the VS1053 chip
        musicPlayer.reset();
        musicPlayer.setVolume(20, 20);
       
        // 3. SD CARD FIX: Re-initialize the SD Card
        if (!SD.begin(CARDCS)) {
          Serial.println("SD re-initialization FAILED! Check wiring/power.");
        } else {
          Serial.println("SD re-initialized successfully, ready for next file operation.");
        }
       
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
        Serial.println("Failed to start playback (file might not exist or plugin needs reload).");
      } else {
        while (musicPlayer.playingMusic) {
          musicPlayer.feedBuffer();
          delay(10);
        }
        Serial.println("Playback finished");
      }
    }


    // List SD files
    if (cmd == 'l') listSDFiles();
  }


  // Feed recording data to SD
  if (isRecording) feedRecordingData();
}


void feedRecordingData() {
  while (musicPlayer.recordedWordsWaiting()) {
    uint16_t w = musicPlayer.recordedReadWord();
    byte buf[2] = { (byte)(w >> 8), (byte)(w & 0xFF) };
    // This is where the actual writing to the SD card happens
    recordingFile.write(buf, 2);
  }
}


void listSDFiles() {
  File root = SD.open("/");
  root.rewindDirectory();
  Serial.println("SD card files:");
  File entry;
  while ((entry = root.openNextFile())) {
    Serial.print(" - ");
    Serial.println(entry.name());
    entry.close();
  }
  root.close();
}

