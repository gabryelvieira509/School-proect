#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// ==========================================
// HARDWARE
// ==========================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

#define SDA_PIN 21
#define SCL_PIN 22
#define BUZZER_PIN 25

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ==========================================
// SETTINGS
// ==========================================

const unsigned long ANIMATION_TIME = 10000;
const unsigned long FRAME_TIME = 25;

const float SMOOTHNESS = 0.12;

bool soundEnabled = true;
bool scarEnabled = true;
bool aiMode = false;
bool aiSpeaking = false;
bool tracking = false;
int trackingX = 0, trackingY = 0;
unsigned long lastTracking = 0;
char trackingPacket[5];
int trackingIndex = -1;

unsigned long lastAICommand = 0;
const unsigned long AI_TIMEOUT = 120000;

// ==========================================
// ANIMATIONS
// ==========================================

enum Animation {
  LEADER,
  VIGILANCE,
  CONCENTRATION,
  JUDGMENT,
  APPROVAL,
  SPEECH,
  REFLECTION,
  REST,
  ANIMATION_COUNT
};

Animation currentAnimation = LEADER;

const char* animationNames[] = {
  "Leader",
  "Vigilance",
  "Concentration",
  "Judgment",
  "Approval",
  "Speech",
  "Reflection",
  "Rest"
};

// ==========================================
// FACE STRUCTURE
// ==========================================

struct Face {
  float lookX;
  float lookY;

  float leftHeight;
  float rightHeight;

  float leftSlope;
  float rightSlope;

  float eyeWidth;
  float smile;
};

Face current = {
  0, 0,
  27, 27,
  5, -5,
  42, 0
};

Face target = current;

// ==========================================
// TIMING
// ==========================================

unsigned long animationStarted = 0;
unsigned long lastFrame = 0;

unsigned long nextBlink = 4000;
unsigned long blinkStarted = 0;

bool blinking = false;

float blinkAmount = 1.0;

// ==========================================
// ROBOTIC SOUNDS
// ==========================================

struct Note {
  int frequency;
  int duration;
  int pause;
};

const Note startupSound[] = {
  {220, 180, 50},
  {330, 150, 40},
  {440, 150, 40},
  {660, 250, 0}
};

const Note leaderSound[] = {
  {330, 120, 40},
  {440, 150, 0}
};

const Note vigilanceSound[] = {
  {450, 80, 100},
  {500, 100, 0}
};

const Note concentrationSound[] = {
  {260, 180, 40},
  {220, 150, 0}
};

const Note judgmentSound[] = {
  {350, 120, 60},
  {480, 200, 0}
};

const Note approvalSound[] = {
  {330, 100, 40},
  {440, 100, 40},
  {550, 200, 0}
};

const Note speechSound[] = {
  {300, 150, 40},
  {420, 100, 30},
  {350, 180, 120},
  {480, 100, 30},
  {380, 150, 50},
  {300, 200, 150},
  {440, 120, 40},
  {550, 180, 40},
  {330, 250, 0}
};

const Note reflectionSound[] = {
  {280, 100, 180},
  {350, 120, 180},
  {420, 150, 0}
};

const Note restSound[] = {
  {440, 150, 50},
  {330, 180, 50},
  {220, 250, 0}
};

// ==========================================
// SOUND VARIABLES
// ==========================================

const Note* activeSound = nullptr;

int soundLength = 0;
int noteIndex = 0;

bool soundPlaying = false;
bool notePlaying = false;

unsigned long soundTimer = 0;

// ==========================================
// SOUND SYSTEM
// ==========================================

void playSound(const Note* notes, int length) {

  noTone(BUZZER_PIN);

  soundPlaying = false;
  notePlaying = false;

  if (!soundEnabled || length <= 0) {
    return;
  }

  activeSound = notes;
  soundLength = length;

  noteIndex = 0;

  soundPlaying = true;
  notePlaying = true;

  soundTimer = millis();

  tone(BUZZER_PIN, activeSound[0].frequency);
}

void updateSound() {

  if (!soundPlaying) {
    return;
  }

  unsigned long now = millis();

  if (notePlaying) {

    if (now - soundTimer >=
        activeSound[noteIndex].duration) {

      noTone(BUZZER_PIN);

      notePlaying = false;
      soundTimer = now;
    }

  } else {

    if (now - soundTimer >=
        activeSound[noteIndex].pause) {

      noteIndex++;

      if (noteIndex >= soundLength) {

        soundPlaying = false;

        noTone(BUZZER_PIN);

        return;
      }

      tone(
        BUZZER_PIN,
        activeSound[noteIndex].frequency
      );

      notePlaying = true;
      soundTimer = now;
    }
  }
}

// ==========================================
// ANIMATION SOUNDS
// ==========================================

void playAnimationSound() {

  switch (currentAnimation) {

    case LEADER:
      playSound(leaderSound, 2);
      break;

    case VIGILANCE:
      playSound(vigilanceSound, 2);
      break;

    case CONCENTRATION:
      playSound(concentrationSound, 2);
      break;

    case JUDGMENT:
      playSound(judgmentSound, 2);
      break;

    case APPROVAL:
      playSound(approvalSound, 3);
      break;

    case SPEECH:
      playSound(speechSound, 9);
      break;

    case REFLECTION:
      playSound(reflectionSound, 3);
      break;

    case REST:
      playSound(restSound, 3);
      break;

    default:
      break;
  }
}

// ==========================================
// SMOOTH MOVEMENT
// ==========================================

float smoothValue(float value, float destination) {

  return value +
         (destination - value) * SMOOTHNESS;
}

void smoothFace() {

  current.lookX =
    smoothValue(current.lookX, target.lookX);

  current.lookY =
    smoothValue(current.lookY, target.lookY);

  current.leftHeight =
    smoothValue(
      current.leftHeight,
      target.leftHeight
    );

  current.rightHeight =
    smoothValue(
      current.rightHeight,
      target.rightHeight
    );

  current.leftSlope =
    smoothValue(
      current.leftSlope,
      target.leftSlope
    );

  current.rightSlope =
    smoothValue(
      current.rightSlope,
      target.rightSlope
    );

  current.eyeWidth =
    smoothValue(
      current.eyeWidth,
      target.eyeWidth
    );

  current.smile =
    smoothValue(current.smile, target.smile);
}

// ==========================================
// DEFAULT LEADER FACE
// ==========================================

void defaultFace() {

  target.lookX = 0;
  target.lookY = 0;

  target.leftHeight = 27;
  target.rightHeight = 27;

  target.leftSlope = 5;
  target.rightSlope = -5;

  target.eyeWidth = 42;

  target.smile = 0;
}

// ==========================================
// PERSONALITY ANIMATIONS
// ==========================================

void updateAnimation() {

  float t =
    (millis() - animationStarted) / 1000.0;

  defaultFace();

  switch (currentAnimation) {

    // Calm, serious and confident

    case LEADER:

      target.lookY = sin(t * 0.9) * 0.8;

      break;

    // Slowly observes the surroundings

    case VIGILANCE:

      if (t < 2) {

        target.lookX = 0;

      } else if (t < 4) {

        target.lookX = -8;

      } else if (t < 6) {

        target.lookX = 0;

      } else if (t < 8) {

        target.lookX = 8;

      } else {

        target.lookX = 0;
      }

      target.leftHeight = 25;
      target.rightHeight = 25;

      break;

    // Deep concentration

    case CONCENTRATION:

      target.leftHeight = 17;
      target.rightHeight = 17;

      target.leftSlope = 7;
      target.rightSlope = -7;

      target.lookY = 2;

      break;

    // Evaluating a situation

    case JUDGMENT:

      target.leftHeight = 19;
      target.rightHeight = 32;

      target.leftSlope = 5;
      target.rightSlope = -1;

      target.lookX = 3;

      break;

    // Small, controlled smile

    case APPROVAL:

      target.leftHeight = 23;
      target.rightHeight = 23;

      target.leftSlope = 1;
      target.rightSlope = -1;

      target.smile = 0.65;

      break;

    // Presidential speech

    case SPEECH:

      target.leftHeight = 26;
      target.rightHeight = 26;

      target.leftSlope = 4;
      target.rightSlope = -4;

      target.lookY = sin(t * 1.5) * 1.5;

      break;

    // Reflecting on a decision

    case REFLECTION:

      target.lookX = 5;
      target.lookY = -5;

      target.leftHeight = 23;
      target.rightHeight = 26;

      target.leftSlope = 2;
      target.rightSlope = -2;

      break;

    // Calm resting expression

    case REST:

      target.leftHeight = 4;
      target.rightHeight = 4;

      target.leftSlope = 0;
      target.rightSlope = 0;

      target.lookY = 4;

      break;

    default:
      break;
  }
}

// ==========================================
// NATURAL BLINKING
// ==========================================

void updateBlink() {

  unsigned long now = millis();

  if (!blinking &&
      (int32_t)(now - nextBlink) >= 0) {

    blinking = true;

    blinkStarted = now;
  }

  if (!blinking) {
    return;
  }

  unsigned long elapsed =
    now - blinkStarted;

  if (elapsed < 120) {

    blinkAmount =
      1.0 - elapsed / 120.0;

  } else if (elapsed < 210) {

    blinkAmount = 0;

  } else if (elapsed < 390) {

    blinkAmount =
      (elapsed - 210) / 180.0;

  } else {

    blinking = false;

    blinkAmount = 1.0;

    nextBlink =
      now + random(3500, 7500);
  }
}

// ==========================================
// DRAW EYE
// ==========================================

void drawEye(
  int centerX,
  int centerY,
  float width,
  float height,
  float slope
) {

  int w = (int)width;

  int h = max(
    3,
    (int)(height * blinkAmount)
  );

  int x = centerX - w / 2;
  int y = centerY - h / 2;

  int radius = min(5, h / 2);

  display.fillRoundRect(
    x,
    y,
    w,
    h,
    radius,
    SSD1306_WHITE
  );

  int tilt = min(
    h / 2,
    (int)abs(slope * blinkAmount)
  );

  // Left eye eyelid

  if (slope > 0 && tilt > 0) {

    display.fillTriangle(
      x, y,
      x + w - 1, y,
      x + w - 1, y + tilt,
      SSD1306_BLACK
    );
  }

  // Right eye eyelid

  else if (slope < 0 && tilt > 0) {

    display.fillTriangle(
      x, y,
      x + w - 1, y,
      x, y + tilt,
      SSD1306_BLACK
    );
  }
}

// ==========================================
// PERMANENT STYLIZED SCAR
// ==========================================

void drawScar(int centerX, int centerY) {

  if (!scarEnabled) {
    return;
  }

  // Scar follows the left eye.

  int x = centerX + 2;
  int y = centerY;

  // Upper visible section

  display.drawLine(
    x + 4, y - 22,
    x + 1, y - 13,
    SSD1306_WHITE
  );

  display.drawLine(
    x + 5, y - 22,
    x + 2, y - 13,
    SSD1306_WHITE
  );

  // Dark zigzag crossing the eye

  for (int i = -1; i <= 1; i++) {

    display.drawLine(
      x + 2 + i, y - 13,
      x - 5 + i, y - 1,
      SSD1306_BLACK
    );

    display.drawLine(
      x - 5 + i, y - 1,
      x + 1 + i, y + 2,
      SSD1306_BLACK
    );

    display.drawLine(
      x + 1 + i, y + 2,
      x - 6 + i, y + 14,
      SSD1306_BLACK
    );
  }

  // Lower visible section

  display.drawLine(
    x - 6, y + 14,
    x - 9, y + 20,
    SSD1306_WHITE
  );

  display.drawLine(
    x - 5, y + 14,
    x - 8, y + 20,
    SSD1306_WHITE
  );
}

// ==========================================
// DRAW MOUTH
// ==========================================

void drawMouth() {

  // AI or buzzer speech animation

  if (aiSpeaking ||
      (currentAnimation == SPEECH &&
       soundPlaying && notePlaying)) {

    float t = millis() / 1000.0;

    float movement =
      sin(t * 13.0) * 2.5 +
      sin(t * 21.0) * 1.5;

    int mouthHeight = 6 + movement;

    mouthHeight = constrain(
      mouthHeight, 2, 11
    );

    display.fillRoundRect(
      54,
      52 - mouthHeight / 2,
      20,
      mouthHeight,
      2,
      SSD1306_WHITE
    );

    return;
  }

  // Normal mouth expression

  int smileDepth = current.smile * 5;

  for (int x = -10; x < 10; x++) {

    float n1 = x / 10.0;
    float n2 = (x + 1) / 10.0;

    int y1 = 52 + smileDepth *
             (1 - n1 * n1);

    int y2 = 52 + smileDepth *
             (1 - n2 * n2);

    display.drawLine(
      64 + x, y1,
      65 + x, y2,
      SSD1306_WHITE
    );

    display.drawLine(
      64 + x, y1 + 1,
      65 + x, y2 + 1,
      SSD1306_WHITE
    );
  }
}

// ==========================================
// DRAW COMPLETE FACE
// ==========================================

void drawFace() {

  display.clearDisplay();

  int leftX =
    34 + current.lookX;

  int rightX =
    94 + current.lookX;

  int eyeY =
    28 + current.lookY;

  drawEye(
    leftX,
    eyeY,
    current.eyeWidth,
    current.leftHeight,
    current.leftSlope
  );

  drawEye(
    rightX,
    eyeY,
    current.eyeWidth,
    current.rightHeight,
    current.rightSlope
  );

  // Permanent left-eye scar

  drawScar(leftX, eyeY);

  drawMouth();

  display.display();
}

// ==========================================
// STARTUP ANIMATION
// ==========================================

void startupAnimation() {

  playSound(startupSound, 4);

  unsigned long started = millis();

  while (millis() - started < 2000) {

    updateSound();

    unsigned long elapsed =
      millis() - started;

    int progress =
      elapsed * 104UL / 2000UL;

    display.clearDisplay();

    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(2);
    display.setCursor(28, 5);
    display.print("CMD-01");

    display.setTextSize(1);

    display.setCursor(10, 29);
    display.print("LEADER PROTOCOL");

    display.drawRect(
      9, 46,
      110, 12,
      SSD1306_WHITE
    );

    display.fillRect(
      12, 49,
      progress, 6,
      SSD1306_WHITE
    );

    display.display();

    delay(20);
  }

  noTone(BUZZER_PIN);

  soundPlaying = false;
  notePlaying = false;

  display.clearDisplay();

  display.setTextSize(1);

  display.setCursor(25, 16);
  display.print("SYSTEM READY");

  display.setCursor(13, 34);
  display.print("LEADER ACTIVATED");

  display.display();

  delay(1000);
}

// ==========================================
// ANIMATION SELECTION
// ==========================================

void selectAnimation(Animation animation) {

  currentAnimation = animation;

  animationStarted = millis();

  Serial.print("Animation: ");

  Serial.println(
    animationNames[currentAnimation]
  );

  playAnimationSound();
}

void nextAnimation() {

  selectAnimation(
    (Animation)(
      (currentAnimation + 1) %
      ANIMATION_COUNT
    )
  );
}

// ==========================================
// SERIAL CONTROLS
// ==========================================

void checkSerial() {

  while (Serial.available() > 0) {

    char command = Serial.read();

    // Fixed-length packet: @XXYY, encoded as decimal offsets + 50.
    if (command == '@') { trackingIndex = 0; continue; }
    if (trackingIndex >= 0) {
      if (command >= '0' && command <= '9') {
        trackingPacket[trackingIndex++] = command;
        if (trackingIndex == 4) {
          trackingPacket[4] = 0;
          trackingX = constrain((trackingPacket[0]-'0')*10 + trackingPacket[1]-'0'-50, -10, 10);
          trackingY = constrain((trackingPacket[2]-'0')*10 + trackingPacket[3]-'0'-50, -5, 3);
          tracking = aiMode;
          lastTracking = millis();
          trackingIndex = -1;
        }
        continue;
      }
      trackingIndex = -1;
    }
    if (command == 'F') { tracking = false; continue; }
    lastAICommand = millis();

    // Activate AI mode
    if (command == 'A') {

      aiMode = true;
      aiSpeaking = false;

      soundEnabled = false;
      soundPlaying = false;
      notePlaying = false;

      noTone(BUZZER_PIN);

      selectAnimation(LEADER);

      Serial.println("AI MODE ACTIVATED");
    }

    // Waiting
    else if (command == 'I') {

      aiSpeaking = false;
      selectAnimation(LEADER);
    }

    // Listening
    else if (command == 'L') {

      aiSpeaking = false;
      selectAnimation(VIGILANCE);
    }

    // Thinking
    else if (command == 'T') {

      aiSpeaking = false;
      selectAnimation(REFLECTION);
    }

    // Speaking
    else if (command == 'V') {

      aiSpeaking = true;
      selectAnimation(SPEECH);
    }

    // Return to automatic animations
    else if (command == 'X') {

      tracking = false;
      aiMode = false;
      aiSpeaking = false;
      soundEnabled = true;

      selectAnimation(LEADER);

      Serial.println("AUTONOMOUS MODE");
    }

    // Original manual controls
    else if (command >= '0' && command <= '7') {

      aiSpeaking = false;
      selectAnimation((Animation)(command - '0'));
    }

    else if (command == 'n') {
      nextAnimation();
    }

    else if (command == 'c') {
      scarEnabled = !scarEnabled;
    }

    else if (command == 'm') {

      soundEnabled = false;
      soundPlaying = false;
      notePlaying = false;

      noTone(BUZZER_PIN);
    }

    else if (command == 's' && !aiMode) {

      soundEnabled = true;
      playAnimationSound();
    }
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(9600);

  pinMode(BUZZER_PIN, OUTPUT);

  Wire.begin(SDA_PIN, SCL_PIN);

  if (!display.begin(
    SSD1306_SWITCHCAPVCC,
    0x3C
  )) {

    Serial.println("OLED NOT FOUND");

    while (true) {
      delay(100);
    }
  }

  randomSeed(micros());

  display.clearDisplay();
  display.display();

  startupAnimation();

  selectAnimation(LEADER);

  nextBlink = millis() + 4000;

  Serial.println("COMMANDER-01 V4 ONLINE");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  checkSerial();

  updateSound();

  unsigned long now = millis();

  // Return to autonomous mode
  // if the computer stops communicating

  if (aiMode &&
      now - lastAICommand >= AI_TIMEOUT) {

    tracking = false;
    aiMode = false;
    aiSpeaking = false;
    soundEnabled = true;

    selectAnimation(LEADER);
  }

  // Automatic animations only
  // when AI mode is disabled

  if (!aiMode &&
      now - animationStarted >= ANIMATION_TIME) {

    nextAnimation();
  }

  if (now - lastFrame >= FRAME_TIME) {

    lastFrame = now;

    updateAnimation();
    if (aiMode && tracking && now - lastTracking < 1000) {
      target.lookX = trackingX;
      target.lookY = trackingY;
    }
    updateBlink();
    smoothFace();
    drawFace();
  }
}