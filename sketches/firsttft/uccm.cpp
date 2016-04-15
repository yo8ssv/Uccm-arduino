#include <Adafruit_TFTLCD.h> // Hardware-specific library

extern boolean dCurrentFFOM;
extern String newFFOM;
extern String currentFFOM;

extern boolean dCurrentTFOM;
extern String newTFOM;
extern String currentTFOM;

extern boolean dCurrentHold;
extern String newHold;
extern String currentHold;

extern boolean dCurrentSurveyProgress;
extern String newSurveyProgress;
extern String currentSurveyProgress;

extern boolean dDiagLoopPhase;
extern String newDiagLoopPhase;
extern String currentDiagLoopPhase;

extern boolean dDiagLoopGPS;
extern String newDiagLoopGPS;
extern String currentDiagLoopGPS;

extern boolean dDiagLoopFreq;
extern String newDiagLoopFreq;
extern String currentDiagLoopFreq;

extern boolean dDiagLoopTemp;
extern String newDiagLoopTemp;
extern String currentDiagLoopTemp;

bool atPrompt = false;

int promptPhase = 0;
char pattern[] = { 13, 10, 85, 67, 67, 77, 45, 80, 32, 62, 32 };

char uccmOutput[2048];
int writeIndex = 0;
int readIndex = 0;

void pushBuffer(char c) {
  uccmOutput[writeIndex] = c;
  writeIndex++;
  if (writeIndex >= 2048) writeIndex = 0;

  if (writeIndex == readIndex) {
    readIndex++;
    if (readIndex >= 2048) readIndex = 0;
  }
}

void clearBuffer() {
  writeIndex = 0;
  readIndex = 0;
}

unsigned int bufferLength() {
  if (writeIndex == readIndex) {
    return 0;
  }
  else if (writeIndex > readIndex) {
    return writeIndex - readIndex;
  }
  else
  {
    return writeIndex + 2048 - readIndex;
  }
}

char getBufferChar(int offset) {
  int realOffset = readIndex + offset;
  if (realOffset >= 2048) realOffset -= 2048;
  return uccmOutput[realOffset];
}

int getNumLines() {
  int lines = 0;
  for (int i = 0; i < bufferLength(); i++) {
    char c = getBufferChar(i);
    if (c == 10) lines++;
  }
  return lines;
}

void extractLine(int n, String &s) {

  int foundLines = 0;
  int index = 0;

  int linesToSkip = n;

  while (linesToSkip > foundLines) {
    char c = getBufferChar(index);
    if (c == 10) foundLines++;
    index++;
  }

  char c = getBufferChar(index);

  while (c != 13) {
    s += c;
    index++;
    c = getBufferChar(index);
  }
}




bool atUCCMPrompt() {
  return atPrompt;
}

bool promptDetector(char c) {

  atPrompt = false;

  if (c != pattern[promptPhase]) {
    promptPhase = 0;
    return atPrompt;
  }

  promptPhase++;

  if (promptPhase == 11) {
    promptPhase = 0;
    atPrompt = true;
    Serial.print("@");
    Serial.print(bufferLength());
    Serial.print("@");
  }

  return atPrompt;
}

void relayUCCMSerial()
{
  while (Serial3.available()) {

    int inByte = Serial3.read();
    Serial.write(inByte);
    promptDetector(inByte);
    pushBuffer(inByte);
  }
}


int commandCount = 0;
enum commandState { IDLE, WAIT_PROMPT, WAIT_RESPONSE, SEND_COMMAND, COMPLETED, DELAY };
commandState currentCommandState = IDLE;
unsigned long lastCommandTransition = 0L;

const char* commandToSend;

void sendCommand(const char* s) {

  commandToSend = s;
  currentCommandState = atPrompt ? WAIT_PROMPT : SEND_COMMAND;

  if (currentCommandState == WAIT_PROMPT) return;

  // Send Command
  atPrompt = false;
  currentCommandState = WAIT_RESPONSE;
  lastCommandTransition = millis();
  clearBuffer();
  Serial3.println(commandToSend);
}

boolean commandCompleted() {
  if (currentCommandState == IDLE) return false;

  if (currentCommandState == WAIT_PROMPT) {
    if (atPrompt) {
      // Send Command
      atPrompt = false;
      currentCommandState = WAIT_RESPONSE;
      lastCommandTransition = millis();
      clearBuffer();
      Serial3.println(commandToSend);
    }
    else
    {
      unsigned long now = millis();
      if ((now - lastCommandTransition) > 2000L) {
        // Still not reached prompt after 2 seconds... let's kick it
        lastCommandTransition = now;
        Serial3.println("*CLS");
      }
    }
  }

  if (currentCommandState == WAIT_RESPONSE) {
    if (atPrompt) {
      currentCommandState = COMPLETED;
    } else
    {
      unsigned long now = millis();
      if ((now - lastCommandTransition) > 2000L) {
        // Still not reached prompt after 2 seconds... let's kick it
        lastCommandTransition = now;
        currentCommandState = WAIT_PROMPT;
        clearBuffer();
        Serial3.println("*CLS");
      }
    }
  }

  return (currentCommandState == COMPLETED);
}


int currentCommand = 0;
unsigned long lastCommandSent;

void runUCCMCommands() {

  commandCompleted();

  if (currentCommandState == IDLE) {
    lastCommandSent = millis();
    switch (currentCommand) {
      case 0:
        sendCommand("SYNC:FFOM?");
        break;
      case 1:
        sendCommand("SYNC:TFOM?");
        break;
      case 2:
        sendCommand(":GPS:POS:SURV:STAT?");
        break;
      case 3:
        sendCommand(":GPS:POS:SURV:PROG?");
        break;
      case 4:
        sendCommand("DIAG:LOOP?");
        break;
    }
  }

  if (currentCommandState == COMPLETED) {
    
        // Dump Buffer
    //    Serial.println();
    //    Serial.print("Buffer: ");
    //    for (int i = 0; i < bufferLength(); i++) {
    //      char c = getBufferChar(i);
    //      if (c == 10) Serial.print("[LF]");
    //      else if (c == 13) Serial.print("[CR]");
    //      else Serial.print(c);
    //    }
    //    Serial.println();
    //    Serial.print("Lines: ");
    //    Serial.println(getNumLines());

    if ((currentCommand == 0) && (getNumLines() == 3)) {
      // Buffer: SYNC:TFOM?[CR][LF]10-100 ns[CR][LF]Command Complete[CR][LF]UCCM-P >
      dCurrentFFOM = true;
      newFFOM = "FFOM: ";
      extractLine(1, newFFOM);
    }
    else if ((currentCommand == 1) && (getNumLines() == 3)) {
      dCurrentTFOM = true;
      newTFOM = "TFOM: ";
      extractLine(1, newTFOM);
    }
    else if ((currentCommand == 2) && (getNumLines() == 3)) {
      dCurrentHold = true;
      newHold = "";
      extractLine(1, newHold);
      if (newHold == "0") {
        newHold="Hold";
      } else
      {
        newHold="Survey";
      }
    }
    else if ((currentCommand == 3) && (getNumLines() == 3)) {
      dCurrentSurveyProgress = true;
      newSurveyProgress = "Progress: ";
      extractLine(1, newSurveyProgress);
      newSurveyProgress += "%";
    }
    else if ((currentCommand == 4) && (getNumLines() == 16)) {

      dDiagLoopFreq = true;
      newDiagLoopFreq = "";
      extractLine(11, newDiagLoopFreq);

      dDiagLoopPhase = true;
      newDiagLoopPhase = "";
      extractLine(12, newDiagLoopPhase);

      dDiagLoopGPS = true;
      newDiagLoopGPS = "";
      extractLine(13, newDiagLoopGPS);

      dDiagLoopTemp = true;
      newDiagLoopTemp = "";
      extractLine(14, newDiagLoopTemp);

      Serial.println();
      Serial.print("Extracted Phase: ");
      Serial.println(newDiagLoopPhase);
    }


    lastCommandSent = millis();
    currentCommandState = DELAY;
  }

  if (currentCommandState == DELAY) {
    unsigned long now = millis();
    if ((now - lastCommandSent) >= 1000) {

      // Advance to next command
      currentCommand++;
      if (currentCommand > 4) currentCommand = 0;

      currentCommandState = IDLE;
    }
  }

}


