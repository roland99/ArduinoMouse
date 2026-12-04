#include <Mouse.h>
#include <Keyboard.h>
#include <math.h>

// Requires a board with native USB Mouse/Keyboard support (e.g. Leonardo/Micro).
// Position the pointer at (0, 0) during INITIAL_DELAY; do not move it manually
// after that. There is no host cursor feedback, so position error can accumulate.
// These are simulated gestures, not game-aware input or a detection guarantee.

// ==========================================
// SCREEN CONFIGURATION
// ==========================================

const int SCREEN_WIDTH = 2560;
const int SCREEN_HEIGHT = 1362;

const int SQUARE_SIZE = 300;

// Square boundaries
const int LEFT_X = 450;
const int RIGHT_X = SCREEN_WIDTH - 450 - SQUARE_SIZE;

const int VERTICAL_MARGIN = 200;
const int TOP_Y = VERTICAL_MARGIN;
const int BOTTOM_Y = SCREEN_HEIGHT - VERTICAL_MARGIN - SQUARE_SIZE;

// ==========================================
// TIMING CONFIGURATION
// ==========================================

const int INITIAL_DELAY = 10000;

const unsigned long MIN_WAIT = 13000UL;
const unsigned long MAX_WAIT = 39000UL;

// Other waits stay completely still. Idle gestures never press keys or buttons.
const int IDLE_MOVEMENT_PERCENT = 80;

// ==========================================
// MOVEMENT CONFIGURATION
// ==========================================

const unsigned long REPORT_INTERVAL = 8UL;
// Each movement gets a new multiplier; pauses and button timings are unchanged.
const float MIN_DIAGONAL_SPEED_MULTIPLIER = 1.5f;
const float MAX_DIAGONAL_SPEED_MULTIPLIER = 5.0f;
const float MIN_GESTURE_SPEED_MULTIPLIER = 1.0f;
const float MAX_GESTURE_SPEED_MULTIPLIER = 4.0f;
// Free gestures change size; targeted reaches and drags keep their destinations.
const float MIN_GESTURE_SIZE_MULTIPLIER = 1.0f;
const float MAX_GESTURE_SIZE_MULTIPLIER = 3.0f;
const float PI_F = 3.14159265f;
const int EDGE_MARGIN = 12;

// Relative HID counts, not measured screen pixels. Disable pointer acceleration
// and use 1:1 pointer scaling on the host for the closest match.
int currentX = 0;
int currentY = 0;
float cyclePace = 1.0f;
float paceGoal = 1.0f;
int paceCyclesLeft = 0;

// ==========================================
// SQUARE DEFINITIONS
// ==========================================

struct Square {
  int minX;
  int maxX;
  int minY;
  int maxY;
};

// 0 = Top-left
// 1 = Top-right
// 2 = Bottom-left
// 3 = Bottom-right

Square squares[4] = {
  {LEFT_X, LEFT_X + SQUARE_SIZE - 1,
   TOP_Y, TOP_Y + SQUARE_SIZE - 1},

  {RIGHT_X, RIGHT_X + SQUARE_SIZE - 1,
   TOP_Y, TOP_Y + SQUARE_SIZE - 1},

  {LEFT_X, LEFT_X + SQUARE_SIZE - 1,
   BOTTOM_Y, BOTTOM_Y + SQUARE_SIZE - 1},

  {RIGHT_X, RIGHT_X + SQUARE_SIZE - 1,
   BOTTOM_Y, BOTTOM_Y + SQUARE_SIZE - 1}
};

// Diagonal opposite square mapping
int oppositeSquare[4] = {
  3,  // Top-left -> Bottom-right
  2,  // Top-right -> Bottom-left
  1,  // Bottom-left -> Top-right
  0   // Bottom-right -> Top-left
};

// ==========================================
// RANDOM POSITION GENERATOR
// ==========================================

int randomCoordinate(int minimum, int maximum) {
  return random(minimum, maximum + 1);
}

void getRandomPosition(int squareIndex,
                       int &x,
                       int &y) {

  x = randomCoordinate(
    squares[squareIndex].minX,
    squares[squareIndex].maxX
  );

  y = randomCoordinate(
    squares[squareIndex].minY,
    squares[squareIndex].maxY
  );
}

// ==========================================
// MOVEMENT HELPERS
// ==========================================

float randomFloat(float minimum, float maximum) {
  return minimum + (maximum - minimum) * (random(0, 10001) / 10000.0f);
}

unsigned long acceleratedDuration(unsigned long duration, bool diagonalDrag) {
  float minimum = diagonalDrag
    ? MIN_DIAGONAL_SPEED_MULTIPLIER : MIN_GESTURE_SPEED_MULTIPLIER;
  float maximum = diagonalDrag
    ? MAX_DIAGONAL_SPEED_MULTIPLIER : MAX_GESTURE_SPEED_MULTIPLIER;
  float speedMultiplier = randomFloat(minimum, maximum);
  return (unsigned long)(duration / speedMultiplier);
}

unsigned long randomPause(unsigned long minimum, unsigned long maximum) {
  float fraction = (randomFloat(0.0f, 1.0f) + randomFloat(0.0f, 1.0f)) * 0.5f;
  return minimum + (unsigned long)((maximum - minimum) * fraction);
}

unsigned long remainingTime(unsigned long started, unsigned long duration) {
  unsigned long elapsed = millis() - started;
  return elapsed < duration ? duration - elapsed : 0UL;
}

void paceFrame(unsigned long frameStarted, unsigned long started,
               unsigned long duration) {
  unsigned long frameTime = millis() - frameStarted;
  unsigned long remaining = remainingTime(started, duration);
  if (frameTime < REPORT_INTERVAL && remaining > 0UL) {
    delay(min(REPORT_INTERVAL - frameTime, remaining));
  }
}

float smoothProgress(float time, float tempo) {
  float t = time / (time + tempo * (1.0f - time));
  // Evaluate the final half by symmetry to avoid float cancellation near 1.
  bool finishing = t > 0.5f;
  if (finishing) t = 1.0f - t;
  float progress = t * t * t * (10.0f + t * (6.0f * t - 15.0f));
  return finishing ? 1.0f - progress : progress;
}

unsigned long movementDuration(float distance, float pace, bool diagonalDrag) {
  float intended = (160.0f + 190.0f * log(1.0f + distance / 32.0f))
    * cyclePace * pace * randomFloat(0.78f, 1.28f);
  float minimum = 120.0f + distance * 0.3f;
  intended = max(intended, minimum);
  return acceleratedDuration(
    (unsigned long)constrain(intended, 120.0f, 3600.0f), diagonalDrag
  );
}

void constrainTarget(int &x, int &y, int squareIndex) {
  x = constrain(x, 0, SCREEN_WIDTH - 1);
  y = constrain(y, 0, SCREEN_HEIGHT - 1);

  if (squareIndex >= 0) {
    x = constrain(x, squares[squareIndex].minX, squares[squareIndex].maxX);
    y = constrain(y, squares[squareIndex].minY, squares[squareIndex].maxY);
  }
}

void sendPosition(int x, int y, int squareIndex) {
  constrainTarget(x, y, squareIndex);

  while (x != currentX || y != currentY) {
    int dx = x - currentX;
    int dy = y - currentY;
    int largest = max(abs(dx), abs(dy));
    float scale = largest > 127 ? 127.0f / largest : 1.0f;
    int stepX = (int)round(dx * scale);
    int stepY = (int)round(dy * scale);

    Mouse.move(stepX, stepY, 0);
    currentX += stepX;
    currentY += stepY;

    if (x != currentX || y != currentY) {
      delay(REPORT_INTERVAL);
    }
  }
}

// Bounded Bezier reaches with zero endpoint acceleration and continuous sway.
void moveSegment(int targetX, int targetY, unsigned long duration,
                 float restlessness, int squareIndex, bool distorted) {
  constrainTarget(targetX, targetY, squareIndex);
  int startX = currentX;
  int startY = currentY;
  float dx = targetX - startX;
  float dy = targetY - startY;
  float distance = sqrt(dx * dx + dy * dy);

  if (distance < 1.0f) return;

  float normalX = -dy / distance;
  float normalY = dx / distance;
  float curvature = distorted ? randomFloat(0.35f, 0.9f)
    : (random(0, 100) < 70
      ? randomFloat(0.02f, 0.14f) : randomFloat(0.14f, 0.32f));
  float bendLimit = min(distorted ? 650.0f : 260.0f, distance * curvature);
  float side = random(0, 2) == 0 ? -1.0f : 1.0f;
  float bend1 = side * randomFloat(distorted ? 0.55f : 0.25f, 1.0f) * bendLimit;
  float bend2 = side * randomFloat(distorted ? 0.55f : 0.25f, 1.0f) * bendLimit;
  if (random(0, 100) < (distorted ? 65 : 25)) bend2 = -bend2;
  float along1 = distorted ? randomFloat(0.05f, 0.55f) : randomFloat(0.18f, 0.42f);
  float along2 = distorted ? randomFloat(0.45f, 0.95f) : randomFloat(0.58f, 0.88f);
  float control1X = startX + dx * along1 + normalX * bend1;
  float control1Y = startY + dy * along1 + normalY * bend1;
  float control2X = startX + dx * along2 + normalX * bend2;
  float control2Y = startY + dy * along2 + normalY * bend2;
  control1X = constrain(control1X, 0.0f, (float)(SCREEN_WIDTH - 1));
  control1Y = constrain(control1Y, 0.0f, (float)(SCREEN_HEIGHT - 1));
  control2X = constrain(control2X, 0.0f, (float)(SCREEN_WIDTH - 1));
  control2Y = constrain(control2Y, 0.0f, (float)(SCREEN_HEIGHT - 1));

  float tempo = randomFloat(0.7f, 1.5f);
  float phase = randomFloat(0.0f, 2.0f * PI_F);
  float waves = distorted ? randomFloat(1.2f, 3.4f) : randomFloat(0.5f, 1.8f);
  float amplitude = min(restlessness, distance * (distorted ? 0.25f : 0.035f));
  unsigned long started = millis();

  while (true) {
    unsigned long frameStarted = millis();
    unsigned long elapsed = frameStarted - started;
    if (elapsed >= duration) break;

    float time = (float)elapsed / duration;
    float t = smoothProgress(time, tempo);
    float u = 1.0f - t;
    float envelope = 16.0f * t * t * u * u;

    float sway = sin(2.0f * PI_F * waves * t + phase);
    float alongSway = (distorted ? 0.65f : 0.25f)
      * sin(2.0f * PI_F * waves * 1.7f * t - phase);
    float px = u * u * u * startX + 3.0f * u * u * t * control1X
      + 3.0f * u * t * t * control2X + t * t * t * targetX;
    float py = u * u * u * startY + 3.0f * u * u * t * control1Y
      + 3.0f * u * t * t * control2Y + t * t * t * targetY;

    float edgeRoom = min(min(px, SCREEN_WIDTH - 1 - px),
                         min(py, SCREEN_HEIGHT - 1 - py));
    float swaySize = min(amplitude, max(0.0f, edgeRoom * 0.6f)) * envelope;
    px += swaySize * (normalX * sway + dx / distance * alongSway);
    py += swaySize * (normalY * sway + dy / distance * alongSway);
    sendPosition((int)round(px), (int)round(py), squareIndex);
    paceFrame(frameStarted, started, duration);
  }

  // Send the remaining counts instead of just changing the position estimate.
  sendPosition(targetX, targetY, squareIndex);
}

void moveHuman(int targetX, int targetY, int squareIndex, bool dragging) {
  constrainTarget(targetX, targetY, squareIndex);
  float dx = targetX - currentX;
  float dy = targetY - currentY;
  float distance = sqrt(dx * dx + dy * dy);

  if (distance < 1.0f) return;

  unsigned long duration = movementDuration(distance, dragging ? 1.3f : 1.0f, dragging);
  float restlessness = dragging ? randomFloat(0.4f, 1.8f) : randomFloat(18.0f, 100.0f);

  if (distance > 150.0f && random(0, 100) < (dragging ? 15 : 25)) {
    float error = randomFloat(4.0f, min(20.0f, distance * 0.07f));
    if (random(0, 2) == 0) error = -error;
    float lateral = randomFloat(-3.0f, 3.0f);
    int nearX = (int)round(targetX + dx / distance * error - dy / distance * lateral);
    int nearY = (int)round(targetY + dy / distance * error + dx / distance * lateral);
    constrainTarget(nearX, nearY, squareIndex);
    if (nearX != targetX || nearY != targetY) {
      moveSegment(nearX, nearY, duration, restlessness, squareIndex, !dragging);
      delay(randomPause(20UL, 85UL));
      unsigned long correctionDuration = acceleratedDuration(
        randomPause(120UL, 260UL), dragging
      );
      moveSegment(targetX, targetY, correctionDuration, 0.4f, squareIndex, false);
      return;
    }
  }
  moveSegment(targetX, targetY, duration, restlessness, squareIndex, !dragging);
}

// Reflect destinations rather than piling them up against screen edges.
int reflectedCoordinate(float value, int maximum) {
  float span = maximum - 2.0f * EDGE_MARGIN;
  float folded = fmod(value - EDGE_MARGIN, 2.0f * span);
  if (folded < 0.0f) folded += 2.0f * span;
  if (folded > span) folded = 2.0f * span - folded;
  return EDGE_MARGIN + (int)round(folded);
}

float curveRoom() {
  return min(min(currentX, SCREEN_WIDTH - 1 - currentX),
             min(currentY, SCREEN_HEIGHT - 1 - currentY)) - EDGE_MARGIN;
}

// Smooth compression keeps large, distorted loops inside the screen without flat edges.
int boundedCurveCoordinate(float offset, int start, int maximum) {
  float room = offset < 0.0f ? start - EDGE_MARGIN : maximum - EDGE_MARGIN - start;
  float ratio = offset / room;
  return start + (int)round(offset / sqrt(1.0f + ratio * ratio));
}

// Shape parameters stay fixed throughout one continuous, irregular gesture.
bool moveIdleCurve(unsigned long budget, bool figureEight, bool shortArc,
                   float sizeMultiplier) {
  float room = curveRoom();
  if (room < 60.0f) return false;

  float radiusX = randomFloat(18.0f, min(220.0f, room / 3.2f)) * sizeMultiplier;
  float radiusY = radiusX * randomFloat(0.4f, 1.05f);
  float turns = shortArc ? randomFloat(0.18f, 0.6f)
    : randomFloat(0.7f, 1.6f);
  float direction = random(0, 2) == 0 ? -1.0f : 1.0f;
  float length = 2.0f * PI_F * radiusX * turns;
  unsigned long duration = movementDuration(length, figureEight ? 1.7f : 1.35f, false);
  if (duration > budget) return false;

  float rotation = randomFloat(0.0f, 2.0f * PI_F);
  float cosRotation = cos(rotation);
  float sinRotation = sin(rotation);
  float initialAngle = randomFloat(0.0f, 2.0f * PI_F);
  float phase = randomFloat(0.0f, 2.0f * PI_F);
  float radialVariation = randomFloat(0.28f, 0.65f);
  float radialFrequency = randomFloat(1.3f, 3.2f);
  float angularWarp = randomFloat(0.25f, 0.7f);
  float lobeVariation = randomFloat(0.2f, 0.6f);
  float shear = randomFloat(0.3f, 0.75f) * (random(0, 2) == 0 ? -1.0f : 1.0f);
  auto curvePoint = [&](float angle, float &x, float &y) {
    float warpedAngle = angle + angularWarp * sin(1.7f * angle + phase);
    float radialScale = 1.0f
      + radialVariation * sin(radialFrequency * angle + phase);
    y = radiusY * (figureEight ? 0.6f * sin(2.0f * warpedAngle) : sin(warpedAngle))
      * radialScale * (1.0f + lobeVariation * sin(warpedAngle - phase));
    x = radiusX * cos(warpedAngle) * radialScale + shear * y;
  };
  float initialX, initialY;
  curvePoint(initialAngle, initialX, initialY);
  float driftX = randomFloat(-0.35f, 0.35f) * radiusX;
  float driftY = randomFloat(-0.35f, 0.35f) * radiusX;
  float tempo = randomFloat(0.75f, 1.4f);
  int startX = currentX;
  int startY = currentY;
  unsigned long started = millis();

  while (true) {
    unsigned long frameStarted = millis();
    unsigned long elapsed = frameStarted - started;
    float time = elapsed >= duration ? 1.0f : (float)elapsed / duration;
    float t = smoothProgress(time, tempo);
    float angle = initialAngle + direction * 2.0f * PI_F * turns * t;
    float x, y;
    curvePoint(angle, x, y);
    x -= initialX;
    y -= initialY;
    int px = boundedCurveCoordinate(
      x * cosRotation - y * sinRotation + driftX * t, startX, SCREEN_WIDTH - 1
    );
    int py = boundedCurveCoordinate(
      x * sinRotation + y * cosRotation + driftY * t, startY, SCREEN_HEIGHT - 1
    );
    sendPosition(px, py, -1);
    if (elapsed >= duration) break;
    paceFrame(frameStarted, started, duration);
  }
  return true;
}

bool moveIdleGesture(unsigned long budget) {
  int style = random(0, 100);
  if (style >= 58 && curveRoom() >= 60.0f) {
    float sizeMultiplier = randomFloat(MIN_GESTURE_SIZE_MULTIPLIER,
                                       MAX_GESTURE_SIZE_MULTIPLIER);
    return moveIdleCurve(budget, style >= 95, style < 80, sizeMultiplier);
  }

  float heading = randomFloat(0.0f, 2.0f * PI_F);
  float radius = style < 30 ? randomFloat(8.0f, 130.0f)
    : randomFloat(180.0f, 1100.0f);
  int x = reflectedCoordinate(currentX + cos(heading) * radius, SCREEN_WIDTH - 1);
  int y = reflectedCoordinate(currentY + sin(heading) * radius, SCREEN_HEIGHT - 1);
  float dx = x - currentX;
  float dy = y - currentY;
  // Limit growth before scaling so a large reach cannot fold back into a small one.
  float maximumSize = MAX_GESTURE_SIZE_MULTIPLIER;
  if (dx > 0.0f) {
    maximumSize = min(maximumSize, (SCREEN_WIDTH - 1 - EDGE_MARGIN - currentX) / dx);
  } else if (dx < 0.0f) {
    maximumSize = min(maximumSize, (currentX - EDGE_MARGIN) / -dx);
  }
  if (dy > 0.0f) {
    maximumSize = min(maximumSize, (SCREEN_HEIGHT - 1 - EDGE_MARGIN - currentY) / dy);
  } else if (dy < 0.0f) {
    maximumSize = min(maximumSize, (currentY - EDGE_MARGIN) / -dy);
  }
  float sizeMultiplier = randomFloat(MIN_GESTURE_SIZE_MULTIPLIER, maximumSize);
  x = currentX + (int)round(dx * sizeMultiplier);
  y = currentY + (int)round(dy * sizeMultiplier);
  dx = x - currentX;
  dy = y - currentY;
  float distance = sqrt(dx * dx + dy * dy);
  unsigned long duration = movementDuration(distance, 1.0f, false);
  if (duration > budget) return false;
  moveSegment(x, y, duration, randomFloat(18.0f, 85.0f) * sizeMultiplier, -1, true);
  return true;
}

// Pauses, reaches, arcs and loops share the wait budget; a late gesture is
// skipped rather than sped up or allowed to extend the wait.
void waitWithWandering() {
  unsigned long waitTime = randomPause(MIN_WAIT, MAX_WAIT);
  if (random(0, 100) >= IDLE_MOVEMENT_PERCENT) {
    delay(waitTime);
    return;
  }

  unsigned long started = millis();
  unsigned long nextBurst = randomPause(600UL, 3500UL);

  while (true) {
    unsigned long remaining = remainingTime(started, waitTime);
    if (remaining == 0UL) break;
    unsigned long elapsed = millis() - started;
    if (elapsed >= nextBurst && remaining > 700UL) {
      int moves = random(1, 4);
      for (int i = 0; i < moves; i++) {
        remaining = remainingTime(started, waitTime);
        // Reserve time for curve setup and the last HID report.
        if (remaining <= 700UL || !moveIdleGesture(remaining - 40UL)) break;
        unsigned long pause = randomPause(60UL, 380UL);
        remaining = remainingTime(started, waitTime);
        delay(min(pause, remaining));
      }
      nextBurst = millis() - started + randomPause(600UL, 4200UL);
    } else {
      delay(min(20UL, remaining));
    }
  }
}

// ==========================================
// DRAG OPERATION
// ==========================================

void dragTo(int targetX, int targetY) {

  // Press CTRL
  Keyboard.press(KEY_LEFT_CTRL);

  delay(randomPause(60UL, 180UL));

  // Press left mouse button
  Mouse.press(MOUSE_LEFT);

  delay(randomPause(45UL, 140UL));

  // Move while both buttons are held
  moveHuman(targetX, targetY, -1, true);

  delay(randomPause(60UL, 200UL));

  // Release mouse first
  Mouse.release(MOUSE_LEFT);

  delay(randomPause(35UL, 120UL));

  // Release CTRL
  Keyboard.release(KEY_LEFT_CTRL);
}

// ==========================================
// MAIN AUTOMATION CYCLE
// ==========================================

void runCycle() {

  if (paceCyclesLeft == 0) {
    paceGoal = randomFloat(0.75f, 1.35f);
    paceCyclesLeft = random(3, 9);
  }
  cyclePace += (paceGoal - cyclePace) * 0.25f;
  paceCyclesLeft--;

  // Choose a random starting square
  int selectedSquare = random(0, 4);

  // Find random position inside it
  int startX, startY;

  getRandomPosition(
    selectedSquare,
    startX,
    startY
  );

  // Move to the selected square
  moveHuman(startX, startY, -1, false);
  delay(randomPause(100UL, 450UL));

  // Determine diagonally opposite square
  int destinationSquare =
    oppositeSquare[selectedSquare];

  // Generate random destination position
  int destinationX, destinationY;

  getRandomPosition(
    destinationSquare,
    destinationX,
    destinationY
  );

  // Perform CTRL + left mouse drag
  dragTo(destinationX, destinationY);

  waitWithWandering();
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Mouse.begin();
  Keyboard.begin();

  // Initialize random number generator
  randomSeed(analogRead(A0) + micros());
  cyclePace = randomFloat(0.85f, 1.15f);
  paceGoal = cyclePace;
  paceCyclesLeft = random(3, 9);

  // IMPORTANT:
  // Manually position cursor at screen 0,0
  delay(INITIAL_DELAY);

  // Start continuous operation
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  runCycle();

}