#include <Mouse.h>
#include <Keyboard.h>
#include <limits.h>
#include <math.h>

// Requires a board with native USB Mouse/Keyboard support (e.g. Leonardo/Micro).
// Position the pointer at (0, 0) during INITIAL_DELAY; do not move it manually
// after that. There is no host cursor feedback, so position error can accumulate.
// These are simulated gestures, not game-aware input or a detection guarantee.

// Configuration guide:
// Times are milliseconds; distances are relative HID counts, not screen pixels.
// Angles are radians (PI = 180 degrees). Keep every MIN <= its MAX.
// Speed multipliers increase speed; pace multipliers increase duration.
// Tempo must be positive: >1 favors a slower start, <1 an earlier start.
// Shape settings below change geometry, not button/key actions.
constexpr float PI_F = 3.14159265f;

// ==========================================
// SCREEN CONFIGURATION
// ==========================================

constexpr int SCREEN_WIDTH = 2560;
constexpr int SCREEN_HEIGHT = 1362;

constexpr int SQUARE_SIZE = 300;

// Square boundaries
constexpr int HORIZONTAL_MARGIN = 450;
constexpr int LEFT_X = HORIZONTAL_MARGIN;
constexpr int RIGHT_X = SCREEN_WIDTH - HORIZONTAL_MARGIN - SQUARE_SIZE;

constexpr int VERTICAL_MARGIN = 200;
constexpr int TOP_Y = VERTICAL_MARGIN;
constexpr int BOTTOM_Y = SCREEN_HEIGHT - VERTICAL_MARGIN - SQUARE_SIZE;

// ==========================================
// TIMING CONFIGURATION
// ==========================================

constexpr int INITIAL_DELAY = 10000;

constexpr unsigned long MIN_WAIT = 13000UL;
constexpr unsigned long MAX_WAIT = 39000UL;

// Idle mouse movement is chosen separately from keyboard taps.
constexpr int IDLE_MOVEMENT_PERCENT = 70;

// Idle bursts: delay before the first burst, between bursts, and between gestures.
constexpr unsigned long MIN_FIRST_BURST_DELAY = 600UL, MAX_FIRST_BURST_DELAY = 3500UL;
constexpr unsigned long MIN_BURST_DELAY = 600UL, MAX_BURST_DELAY = 4200UL;
constexpr unsigned long MIN_GESTURE_PAUSE = 60UL, MAX_GESTURE_PAUSE = 380UL;
constexpr int MIN_GESTURES_PER_BURST = 1, MAX_GESTURES_PER_BURST = 3;
constexpr unsigned long MIN_PRE_DRAG_PAUSE = 100UL, MAX_PRE_DRAG_PAUSE = 450UL;

// CTRL lead-in, mouse lead-in, mouse release delay, then CTRL release delay.
constexpr unsigned long MIN_CTRL_LEAD = 60UL, MAX_CTRL_LEAD = 180UL;
constexpr unsigned long MIN_MOUSE_LEAD = 45UL, MAX_MOUSE_LEAD = 140UL;
constexpr unsigned long MIN_MOUSE_RELEASE_DELAY = 60UL, MAX_MOUSE_RELEASE_DELAY = 200UL;
constexpr unsigned long MIN_CTRL_RELEASE_DELAY = 35UL, MAX_CTRL_RELEASE_DELAY = 120UL;

// ==========================================
// IDLE KEYBOARD CONFIGURATION
// ==========================================

// At most one keyboard action per wait: a due P pair takes priority over C/V/B,
// which takes priority over an I/U step. Disable P and set both chances to 0
// to disable idle keys entirely.
constexpr bool P_PAIR_ENABLED = true;
constexpr int MIN_CYCLES_PER_P_PAIR = 20, MAX_CYCLES_PER_P_PAIR = 40;
constexpr unsigned long MIN_P_REPEAT_DELAY = 3000UL, MAX_P_REPEAT_DELAY = 10000UL;
constexpr int IU_START_PERCENT = 25;
constexpr int IU_WITH_U_PERCENT = 80; // Otherwise I -> I, also in separate waits
constexpr int CVB_SEQUENCE_PERCENT = 7;
constexpr int MIN_CVB_KEYS = 1, MAX_CVB_KEYS = 3;
constexpr unsigned long MIN_IDLE_KEY_LEAD = 400UL, MAX_IDLE_KEY_LEAD = 1600UL;
constexpr unsigned long MIN_IDLE_KEY_HOLD = 35UL, MAX_IDLE_KEY_HOLD = 80UL;
constexpr unsigned long MIN_CVB_KEY_GAP = 120UL, MAX_CVB_KEY_GAP = 350UL;
constexpr unsigned long MIN_CVB_REPEAT_DELAY = 2000UL, MAX_CVB_REPEAT_DELAY = 4000UL;
static_assert(IU_START_PERCENT >= 0 && CVB_SEQUENCE_PERCENT >= 0
  && IU_START_PERCENT + CVB_SEQUENCE_PERCENT <= 100
  && IU_WITH_U_PERCENT >= 0 && IU_WITH_U_PERCENT <= 100
  && MIN_CVB_KEYS >= 1 && MAX_CVB_KEYS <= 3 && MIN_CVB_KEYS <= MAX_CVB_KEYS
  && MIN_IDLE_KEY_LEAD <= MAX_IDLE_KEY_LEAD
  && MIN_IDLE_KEY_HOLD > 0 && MIN_IDLE_KEY_HOLD <= MAX_IDLE_KEY_HOLD
  && MIN_CYCLES_PER_P_PAIR > 0 && MIN_CYCLES_PER_P_PAIR <= MAX_CYCLES_PER_P_PAIR
  && MIN_P_REPEAT_DELAY > MAX_IDLE_KEY_HOLD && MIN_P_REPEAT_DELAY <= MAX_P_REPEAT_DELAY
  && MIN_CVB_KEY_GAP <= MAX_CVB_KEY_GAP
  && MIN_CVB_REPEAT_DELAY > MAX_IDLE_KEY_HOLD && MIN_CVB_REPEAT_DELAY <= MAX_CVB_REPEAT_DELAY,
  "Idle keyboard chances, counts, and timing ranges must be valid");

// ==========================================
// RIGHT-DRAG CAMERA CONFIGURATION
// ==========================================

// Enable only if the app restores the pointer and uses reversible relative input.
constexpr bool CAMERA_SWEEP_ENABLED = true;
constexpr int MIN_DRAGS_PER_CAMERA_SWEEP = 2, MAX_DRAGS_PER_CAMERA_SWEEP = 5;
// Excursions from the startup view, in HID counts. Each axis can go either way.
constexpr int MIN_CAMERA_SWEEP_X = 48, MAX_CAMERA_SWEEP_X = 100;
constexpr int MIN_CAMERA_SWEEP_Y = 5, MAX_CAMERA_SWEEP_Y = 13;
constexpr float MIN_CAMERA_ARC_BEND = 0.12f, MAX_CAMERA_ARC_BEND = 0.22f; // Fraction of Y travel
// Residual per axis, as a percentage of the sweep on that axis, NOT a camera angle.
// The return target is always relative to startup; these offsets never accumulate.
constexpr int MIN_CAMERA_REST_PERCENT = 1, MAX_CAMERA_REST_PERCENT = 5;
constexpr unsigned long MIN_CAMERA_MOVE_DURATION = 450UL, MAX_CAMERA_MOVE_DURATION = 950UL;
constexpr unsigned long MIN_CAMERA_BUTTON_PAUSE = 50UL, MAX_CAMERA_BUTTON_PAUSE = 120UL;
constexpr unsigned long MIN_CAMERA_TURNAROUND_DELAY = 800UL, MAX_CAMERA_TURNAROUND_DELAY = 2200UL;
constexpr unsigned long CAMERA_RETURN_CAPTURE_DELAY = 250UL; // Minimum hold before return motion
constexpr unsigned long CAMERA_SETTLE_DELAY = 80UL;
constexpr bool CAMERA_TRACE_ENABLED = false; // Log completed camera holds in Serial Monitor (115200)
static_assert(MIN_DRAGS_PER_CAMERA_SWEEP > 0
  && MAX_DRAGS_PER_CAMERA_SWEEP >= MIN_DRAGS_PER_CAMERA_SWEEP
  && MIN_CAMERA_SWEEP_X > 0 && MAX_CAMERA_SWEEP_X >= MIN_CAMERA_SWEEP_X
  && MIN_CAMERA_SWEEP_Y >= 0 && MAX_CAMERA_SWEEP_Y >= MIN_CAMERA_SWEEP_Y
  && MAX_CAMERA_SWEEP_X <= INT_MAX / 2 && MAX_CAMERA_SWEEP_Y <= INT_MAX / 2
  && MIN_CAMERA_ARC_BEND >= 0.0f && MAX_CAMERA_ARC_BEND >= MIN_CAMERA_ARC_BEND
  && MAX_CAMERA_ARC_BEND <= 0.25f
  && MIN_CAMERA_REST_PERCENT >= 0 && MAX_CAMERA_REST_PERCENT >= MIN_CAMERA_REST_PERCENT
  && MAX_CAMERA_REST_PERCENT <= 5
  && MIN_CAMERA_MOVE_DURATION > 0 && MAX_CAMERA_MOVE_DURATION >= MIN_CAMERA_MOVE_DURATION
  && MIN_CAMERA_TURNAROUND_DELAY > 0 && MAX_CAMERA_TURNAROUND_DELAY >= MIN_CAMERA_TURNAROUND_DELAY
  && MAX_CAMERA_BUTTON_PAUSE >= MIN_CAMERA_BUTTON_PAUSE,
  "Camera sweep ranges must be ordered; rest must stay within 0-5%");

// ==========================================
// MOVEMENT CONFIGURATION
// ==========================================

constexpr unsigned long REPORT_INTERVAL = 8UL;
// Each movement gets a new multiplier; pauses and button timings are unchanged.
constexpr float MIN_DIAGONAL_SPEED_MULTIPLIER = 1.5f;
constexpr float MAX_DIAGONAL_SPEED_MULTIPLIER = 4.0f;
constexpr float MIN_GESTURE_SPEED_MULTIPLIER = 1.0f;
constexpr float MAX_GESTURE_SPEED_MULTIPLIER = 3.0f;
// Free gestures change size; targeted reaches and drags keep their destinations.
constexpr float MIN_GESTURE_SIZE_MULTIPLIER = 1.8f;
constexpr float MAX_GESTURE_SIZE_MULTIPLIER = 3.2f;
// Short-reach length or loop radius in HID counts; fades out by twice this size.
constexpr float SMALL_MOVEMENT_SIZE = 60.0f;
constexpr unsigned long SMALL_MOVEMENT_MIN_DURATION = 220UL;
constexpr int EDGE_MARGIN = 12;

// Slowly changing pace across cycles; smoothing must be in (0, 1].
constexpr float MIN_INITIAL_PACE = 0.85f, MAX_INITIAL_PACE = 1.15f;
constexpr float MIN_CYCLE_PACE = 0.75f, MAX_CYCLE_PACE = 1.35f;
constexpr int MIN_PACE_CYCLES = 3, MAX_PACE_CYCLES = 8;
constexpr float PACE_SMOOTHING = 0.25f;
constexpr float DRAG_PACE = 1.3f;
constexpr float REACH_PACE = 1.0f;
constexpr float CURVE_PACE = 1.35f;
constexpr float FIGURE_EIGHT_PACE = 1.7f;

// ==========================================
// IDLE SHAPE MIX AND SIZE
// ==========================================

// Percentages must total 100. A 0 removes a shape from the normal mix.
// Near edges, unavailable curves fall back to large reaches.
constexpr int SMALL_REACH_PERCENT = 30;
constexpr int LARGE_REACH_PERCENT = 28;
constexpr int ARC_PERCENT = 22;
constexpr int CIRCLE_PERCENT = 17;
constexpr int FIGURE_EIGHT_PERCENT = 3;
static_assert(SMALL_REACH_PERCENT >= 0 && LARGE_REACH_PERCENT >= 0
  && ARC_PERCENT >= 0 && CIRCLE_PERCENT >= 0 && FIGURE_EIGHT_PERCENT >= 0
  && SMALL_REACH_PERCENT + LARGE_REACH_PERCENT + ARC_PERCENT
    + CIRCLE_PERCENT + FIGURE_EIGHT_PERCENT == 100,
  "Idle shape percentages must be nonnegative and total 100");

// Base sizes, before the gesture size multiplier and screen-bound fitting.
constexpr float MIN_SMALL_REACH_RADIUS = 8.0f, MAX_SMALL_REACH_RADIUS = 130.0f;
constexpr float MIN_LARGE_REACH_RADIUS = 180.0f, MAX_LARGE_REACH_RADIUS = 1100.0f;
constexpr float MIN_CURVE_RADIUS = 18.0f, MAX_CURVE_RADIUS = 220.0f;
constexpr float MIN_CURVE_ASPECT = 0.4f, MAX_CURVE_ASPECT = 1.05f; // Y radius / X radius
constexpr float MIN_ARC_TURNS = 0.18f, MAX_ARC_TURNS = 0.6f;
constexpr float MIN_LOOP_TURNS = 0.7f, MAX_LOOP_TURNS = 1.6f;
constexpr float MIN_CURVE_ROTATION = 0.0f, MAX_CURVE_ROTATION = 2.0f * PI_F;
constexpr float MIN_CURVE_START_ANGLE = 0.0f, MAX_CURVE_START_ANGLE = 2.0f * PI_F;

// ==========================================
// CIRCLE / ARC / FIGURE-EIGHT DISTORTION
// ==========================================

// Variation is a fraction of the radius; keep radial/lobe variation below 1.
// Frequencies control how often the shape bulges or bends during a turn.
constexpr float MIN_RADIAL_VARIATION = 0.28f, MAX_RADIAL_VARIATION = 0.65f;
constexpr float MIN_RADIAL_FREQUENCY = 1.3f, MAX_RADIAL_FREQUENCY = 3.2f;
constexpr float MIN_ANGULAR_WARP = 0.25f, MAX_ANGULAR_WARP = 0.7f;
constexpr float ANGULAR_WARP_FREQUENCY = 1.7f;
constexpr float MIN_LOBE_VARIATION = 0.2f, MAX_LOBE_VARIATION = 0.6f;
constexpr float MIN_CURVE_SHEAR = 0.3f, MAX_CURVE_SHEAR = 0.75f;
constexpr float MAX_CURVE_DRIFT = 0.35f; // Fraction of X radius, in either direction
constexpr float MIN_CURVE_TEMPO = 0.75f, MAX_CURVE_TEMPO = 1.4f;

// Balance gives opposite lobes scales of 1 +/- balance; keep it below 1.
// Tilts and shear randomly flip sign. Distortion should stay below 1.
constexpr float FIGURE_EIGHT_HEIGHT = 0.6f;
constexpr float MIN_LOBE_BALANCE = 0.25f, MAX_LOBE_BALANCE = 0.5f;
constexpr float MIN_FIRST_LOBE_TILT = 0.15f, MAX_FIRST_LOBE_TILT = 0.4f;
constexpr float MIN_SECOND_LOBE_TILT = 0.15f, MAX_SECOND_LOBE_TILT = 0.55f;
constexpr float MIN_FIRST_LOBE_DISTORTION = 0.15f, MAX_FIRST_LOBE_DISTORTION = 0.45f;
constexpr float MIN_SECOND_LOBE_DISTORTION = 0.15f, MAX_SECOND_LOBE_DISTORTION = 0.45f;
constexpr float FIRST_LOBE_DISTORTION_FREQUENCY = 3.0f;
constexpr float SECOND_LOBE_DISTORTION_FREQUENCY = 2.0f;

// ==========================================
// REACH / DRAG PATH DISTORTION
// ==========================================

// Curvature is relative to travel distance. Higher values make stronger bends.
constexpr int GENTLE_CURVE_PERCENT = 70;
constexpr float MIN_GENTLE_CURVATURE = 0.02f, MAX_GENTLE_CURVATURE = 0.14f;
constexpr float MIN_NORMAL_CURVATURE = 0.14f, MAX_NORMAL_CURVATURE = 0.32f;
constexpr float MIN_DISTORTED_CURVATURE = 0.35f, MAX_DISTORTED_CURVATURE = 0.9f;
constexpr float MAX_NORMAL_BEND = 260.0f, MAX_DISTORTED_BEND = 650.0f;
constexpr float MIN_NORMAL_BEND_FRACTION = 0.25f, MIN_DISTORTED_BEND_FRACTION = 0.55f;
constexpr int NORMAL_S_BEND_PERCENT = 25, DISTORTED_S_BEND_PERCENT = 65;
// Control-point positions along the reach, usually between 0 and 1.
constexpr float MIN_NORMAL_CONTROL1 = 0.18f, MAX_NORMAL_CONTROL1 = 0.42f;
constexpr float MIN_NORMAL_CONTROL2 = 0.58f, MAX_NORMAL_CONTROL2 = 0.88f;
constexpr float MIN_DISTORTED_CONTROL1 = 0.05f, MAX_DISTORTED_CONTROL1 = 0.55f;
constexpr float MIN_DISTORTED_CONTROL2 = 0.45f, MAX_DISTORTED_CONTROL2 = 0.95f;
constexpr float MIN_REACH_TEMPO = 0.7f, MAX_REACH_TEMPO = 1.5f;
constexpr float MIN_NORMAL_WAVES = 0.5f, MAX_NORMAL_WAVES = 1.8f;
constexpr float MIN_DISTORTED_WAVES = 1.2f, MAX_DISTORTED_WAVES = 3.4f;
constexpr float NORMAL_SWAY_FRACTION = 0.035f, DISTORTED_SWAY_FRACTION = 0.25f;
constexpr float NORMAL_ALONG_SWAY = 0.25f, DISTORTED_ALONG_SWAY = 0.65f;
constexpr float ALONG_SWAY_FREQUENCY = 1.7f;
constexpr float MIN_DRAG_SWAY = 0.4f, MAX_DRAG_SWAY = 1.8f;
constexpr float MIN_REACH_SWAY = 18.0f, MAX_REACH_SWAY = 100.0f;
constexpr float MIN_IDLE_SWAY = 18.0f, MAX_IDLE_SWAY = 85.0f;

// ==========================================
// OVERSHOOT AND CORRECTION
// ==========================================

constexpr float MIN_OVERSHOOT_DISTANCE = 150.0f;
constexpr int DRAG_OVERSHOOT_PERCENT = 15, REACH_OVERSHOOT_PERCENT = 25;
constexpr float MIN_OVERSHOOT = 4.0f, MAX_OVERSHOOT = 20.0f;
constexpr float OVERSHOOT_DISTANCE_FRACTION = 0.07f;
constexpr float MAX_OVERSHOOT_LATERAL = 3.0f;
constexpr float CORRECTION_SWAY = 0.4f;
constexpr unsigned long MIN_CORRECTION_PAUSE = 20UL, MAX_CORRECTION_PAUSE = 85UL;
constexpr unsigned long MIN_CORRECTION_DURATION = 120UL, MAX_CORRECTION_DURATION = 260UL;

// ==========================================
// ADVANCED TIMING AND EDGE FITTING
// ==========================================

// Base duration = (base + log scale * log(1 + distance / distance scale))
//                 * cycle pace * movement pace * jitter, before speed adjustment.
constexpr float BASE_MOVEMENT_DURATION = 160.0f;
constexpr float MOVEMENT_LOG_SCALE = 190.0f;
constexpr float MOVEMENT_DISTANCE_SCALE = 32.0f;
constexpr float MIN_DURATION_JITTER = 0.78f, MAX_DURATION_JITTER = 1.28f;
constexpr float MIN_BASE_DURATION = 120.0f, MAX_BASE_DURATION = 3600.0f;
constexpr float MIN_DURATION_PER_COUNT = 0.3f;
// MIN_CURVE_RADIUS must fit in MIN_CURVE_ROOM / CURVE_ROOM_DIVISOR.
constexpr float MIN_CURVE_ROOM = 60.0f;
constexpr float CURVE_ROOM_DIVISOR = 3.2f;
constexpr float EDGE_SWAY_FRACTION = 0.6f; // Keep <= 0.6 to avoid clipping strong sway.
constexpr int CURVE_FOOTPRINT_SAMPLES = 12;
constexpr unsigned long MIN_IDLE_GESTURE_BUDGET = 700UL;
constexpr unsigned long IDLE_GESTURE_RESERVE = 40UL;
constexpr unsigned long IDLE_POLL_INTERVAL = 20UL;
static_assert(REPORT_INTERVAL > 0 && IDLE_POLL_INTERVAL > 0 && SMALL_MOVEMENT_SIZE > 0.0f
  && MOVEMENT_DISTANCE_SCALE > 0.0f && CURVE_FOOTPRINT_SAMPLES > 0
  && CURVE_ROOM_DIVISOR > 0.0f && MIN_CURVE_RADIUS >= 0.0f
  && MAX_CURVE_RADIUS >= MIN_CURVE_RADIUS
  && MIN_CURVE_ROOM / CURVE_ROOM_DIVISOR >= MIN_CURVE_RADIUS
  && MIN_IDLE_GESTURE_BUDGET > IDLE_GESTURE_RESERVE,
  "Timing and curve limits must leave valid sampling, radius, and wait ranges");
static_assert(MIN_DIAGONAL_SPEED_MULTIPLIER > 0.0f
  && MAX_DIAGONAL_SPEED_MULTIPLIER >= MIN_DIAGONAL_SPEED_MULTIPLIER
  && MIN_GESTURE_SPEED_MULTIPLIER > 0.0f
  && MAX_GESTURE_SPEED_MULTIPLIER >= MIN_GESTURE_SPEED_MULTIPLIER
  && MIN_GESTURE_SIZE_MULTIPLIER > 0.0f
  && MAX_GESTURE_SIZE_MULTIPLIER >= MIN_GESTURE_SIZE_MULTIPLIER
  && MIN_GESTURES_PER_BURST > 0 && MAX_GESTURES_PER_BURST >= MIN_GESTURES_PER_BURST
  && MIN_PACE_CYCLES > 0 && MAX_PACE_CYCLES >= MIN_PACE_CYCLES,
  "Speed, size, burst, and pace ranges must be positive and ordered");

// ==========================================
// RUNTIME STATE (NOT CONFIGURATION)
// ==========================================

// Relative HID counts, not measured screen pixels. Disable pointer acceleration
// and use 1:1 pointer scaling on the host for the closest match.
int currentX = 0;
int currentY = 0;
float cyclePace = 1.0f;
float paceGoal = 1.0f;
int paceCyclesLeft = 0;

// The app captures the pointer during a right drag. Keep camera counts separate.
int cameraX = 0, cameraY = 0;
int dragsUntilCameraSweep = 0;

enum class IUPhase { Idle, FirstU, SecondU, ClosingI };
IUPhase iuPhase = IUPhase::Idle;
int cyclesUntilPPair = 0;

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

unsigned long limitSmallMovementSpeed(unsigned long duration, float size) {
  float fade = constrain((size - SMALL_MOVEMENT_SIZE) / SMALL_MOVEMENT_SIZE, 0.0f, 1.0f);
  fade = fade * fade * (3.0f - 2.0f * fade);
  unsigned long minimum = (unsigned long)(SMALL_MOVEMENT_MIN_DURATION * (1.0f - fade));
  return max(duration, minimum);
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
  float intended = (BASE_MOVEMENT_DURATION
    + MOVEMENT_LOG_SCALE * log(1.0f + distance / MOVEMENT_DISTANCE_SCALE))
    * cyclePace * pace * randomFloat(MIN_DURATION_JITTER, MAX_DURATION_JITTER);
  float minimum = MIN_BASE_DURATION + distance * MIN_DURATION_PER_COUNT;
  intended = max(intended, minimum);
  unsigned long duration = acceleratedDuration(
    (unsigned long)constrain(intended, MIN_BASE_DURATION, MAX_BASE_DURATION), diagonalDrag
  );
  return limitSmallMovementSpeed(duration, distance);
}

void constrainTarget(int &x, int &y, int squareIndex) {
  x = constrain(x, 0, SCREEN_WIDTH - 1);
  y = constrain(y, 0, SCREEN_HEIGHT - 1);

  if (squareIndex >= 0) {
    x = constrain(x, squares[squareIndex].minX, squares[squareIndex].maxX);
    y = constrain(y, squares[squareIndex].minY, squares[squareIndex].maxY);
  }
}

void sendRelativePosition(int x, int y, int &positionX, int &positionY) {
  while (x != positionX || y != positionY) {
    int dx = x - positionX;
    int dy = y - positionY;
    int largest = max(abs(dx), abs(dy));
    float scale = largest > 127 ? 127.0f / largest : 1.0f;
    int stepX = (int)round(dx * scale);
    int stepY = (int)round(dy * scale);

    Mouse.move(stepX, stepY, 0);
    positionX += stepX;
    positionY += stepY;

    if (x != positionX || y != positionY) {
      delay(REPORT_INTERVAL);
    }
  }
}

void sendPosition(int x, int y, int squareIndex) {
  constrainTarget(x, y, squareIndex);
  sendRelativePosition(x, y, currentX, currentY);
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
  duration = limitSmallMovementSpeed(duration, distance);

  float normalX = -dy / distance;
  float normalY = dx / distance;
  float curvature = distorted ? randomFloat(MIN_DISTORTED_CURVATURE, MAX_DISTORTED_CURVATURE)
    : (random(0, 100) < GENTLE_CURVE_PERCENT
      ? randomFloat(MIN_GENTLE_CURVATURE, MAX_GENTLE_CURVATURE)
      : randomFloat(MIN_NORMAL_CURVATURE, MAX_NORMAL_CURVATURE));
  float bendLimit = min(distorted ? MAX_DISTORTED_BEND : MAX_NORMAL_BEND, distance * curvature);
  float side = random(0, 2) == 0 ? -1.0f : 1.0f;
  float minimumBend = distorted ? MIN_DISTORTED_BEND_FRACTION : MIN_NORMAL_BEND_FRACTION;
  float bend1 = side * randomFloat(minimumBend, 1.0f) * bendLimit;
  float bend2 = side * randomFloat(minimumBend, 1.0f) * bendLimit;
  if (random(0, 100) < (distorted ? DISTORTED_S_BEND_PERCENT : NORMAL_S_BEND_PERCENT)) {
    bend2 = -bend2;
  }
  float along1 = distorted ? randomFloat(MIN_DISTORTED_CONTROL1, MAX_DISTORTED_CONTROL1)
    : randomFloat(MIN_NORMAL_CONTROL1, MAX_NORMAL_CONTROL1);
  float along2 = distorted ? randomFloat(MIN_DISTORTED_CONTROL2, MAX_DISTORTED_CONTROL2)
    : randomFloat(MIN_NORMAL_CONTROL2, MAX_NORMAL_CONTROL2);
  float control1X = startX + dx * along1 + normalX * bend1;
  float control1Y = startY + dy * along1 + normalY * bend1;
  float control2X = startX + dx * along2 + normalX * bend2;
  float control2Y = startY + dy * along2 + normalY * bend2;
  control1X = constrain(control1X, 0.0f, (float)(SCREEN_WIDTH - 1));
  control1Y = constrain(control1Y, 0.0f, (float)(SCREEN_HEIGHT - 1));
  control2X = constrain(control2X, 0.0f, (float)(SCREEN_WIDTH - 1));
  control2Y = constrain(control2Y, 0.0f, (float)(SCREEN_HEIGHT - 1));

  float tempo = randomFloat(MIN_REACH_TEMPO, MAX_REACH_TEMPO);
  float phase = randomFloat(0.0f, 2.0f * PI_F);
  float waves = distorted ? randomFloat(MIN_DISTORTED_WAVES, MAX_DISTORTED_WAVES)
    : randomFloat(MIN_NORMAL_WAVES, MAX_NORMAL_WAVES);
  float amplitude = min(restlessness,
    distance * (distorted ? DISTORTED_SWAY_FRACTION : NORMAL_SWAY_FRACTION));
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
    float alongSway = (distorted ? DISTORTED_ALONG_SWAY : NORMAL_ALONG_SWAY)
      * sin(2.0f * PI_F * waves * ALONG_SWAY_FREQUENCY * t - phase);
    float px = u * u * u * startX + 3.0f * u * u * t * control1X
      + 3.0f * u * t * t * control2X + t * t * t * targetX;
    float py = u * u * u * startY + 3.0f * u * u * t * control1Y
      + 3.0f * u * t * t * control2Y + t * t * t * targetY;

    float edgeRoom = min(min(px, SCREEN_WIDTH - 1 - px),
                         min(py, SCREEN_HEIGHT - 1 - py));
    float swaySize = min(amplitude, max(0.0f, edgeRoom * EDGE_SWAY_FRACTION)) * envelope;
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

  unsigned long duration = movementDuration(distance, dragging ? DRAG_PACE : REACH_PACE, dragging);
  float restlessness = dragging ? randomFloat(MIN_DRAG_SWAY, MAX_DRAG_SWAY)
    : randomFloat(MIN_REACH_SWAY, MAX_REACH_SWAY);

  if (distance > MIN_OVERSHOOT_DISTANCE
      && random(0, 100) < (dragging ? DRAG_OVERSHOOT_PERCENT : REACH_OVERSHOOT_PERCENT)) {
    float error = randomFloat(MIN_OVERSHOOT,
      min(MAX_OVERSHOOT, distance * OVERSHOOT_DISTANCE_FRACTION));
    if (random(0, 2) == 0) error = -error;
    float lateral = randomFloat(-MAX_OVERSHOOT_LATERAL, MAX_OVERSHOOT_LATERAL);
    int nearX = (int)round(targetX + dx / distance * error - dy / distance * lateral);
    int nearY = (int)round(targetY + dy / distance * error + dx / distance * lateral);
    constrainTarget(nearX, nearY, squareIndex);
    if (nearX != targetX || nearY != targetY) {
      moveSegment(nearX, nearY, duration, restlessness, squareIndex, !dragging);
      delay(randomPause(MIN_CORRECTION_PAUSE, MAX_CORRECTION_PAUSE));
      unsigned long correctionDuration = acceleratedDuration(
        randomPause(MIN_CORRECTION_DURATION, MAX_CORRECTION_DURATION), dragging
      );
      moveSegment(targetX, targetY, correctionDuration, CORRECTION_SWAY, squareIndex, false);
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
  if (room < MIN_CURVE_ROOM) return false;
  unsigned long setupStarted = millis();

  float radiusX = randomFloat(MIN_CURVE_RADIUS,
    min(MAX_CURVE_RADIUS, room / CURVE_ROOM_DIVISOR)) * sizeMultiplier;
  float radiusY = radiusX * randomFloat(MIN_CURVE_ASPECT, MAX_CURVE_ASPECT);
  float turns = shortArc ? randomFloat(MIN_ARC_TURNS, MAX_ARC_TURNS)
    : randomFloat(MIN_LOOP_TURNS, MAX_LOOP_TURNS);
  float direction = random(0, 2) == 0 ? -1.0f : 1.0f;
  float length = 2.0f * PI_F * radiusX * turns;
  unsigned long duration = movementDuration(length, figureEight ? FIGURE_EIGHT_PACE : CURVE_PACE, false);
  if (duration > budget) return false;

  float rotation = randomFloat(MIN_CURVE_ROTATION, MAX_CURVE_ROTATION);
  float cosRotation = cos(rotation);
  float sinRotation = sin(rotation);
  float initialAngle = randomFloat(MIN_CURVE_START_ANGLE, MAX_CURVE_START_ANGLE);
  float phase = randomFloat(0.0f, 2.0f * PI_F);
  float radialVariation = randomFloat(MIN_RADIAL_VARIATION, MAX_RADIAL_VARIATION);
  float radialFrequency = randomFloat(MIN_RADIAL_FREQUENCY, MAX_RADIAL_FREQUENCY);
  float angularWarp = randomFloat(MIN_ANGULAR_WARP, MAX_ANGULAR_WARP);
  float lobeVariation = randomFloat(MIN_LOBE_VARIATION, MAX_LOBE_VARIATION);
  float shear = randomFloat(MIN_CURVE_SHEAR, MAX_CURVE_SHEAR)
    * (random(0, 2) == 0 ? -1.0f : 1.0f);
  float lobeBalance = 0.0f;
  float firstLobeTilt = 0.0f;
  float secondLobeTilt = 0.0f;
  float firstLobeDistortion = 0.0f;
  float secondLobeDistortion = 0.0f;
  if (figureEight) {
    lobeBalance = randomFloat(MIN_LOBE_BALANCE, MAX_LOBE_BALANCE)
      * (random(0, 2) == 0 ? -1.0f : 1.0f);
    float tiltDirection = random(0, 2) == 0 ? -1.0f : 1.0f;
    firstLobeTilt = tiltDirection * randomFloat(MIN_FIRST_LOBE_TILT, MAX_FIRST_LOBE_TILT);
    secondLobeTilt = -tiltDirection * randomFloat(MIN_SECOND_LOBE_TILT, MAX_SECOND_LOBE_TILT);
    firstLobeDistortion = randomFloat(MIN_FIRST_LOBE_DISTORTION, MAX_FIRST_LOBE_DISTORTION);
    secondLobeDistortion = randomFloat(MIN_SECOND_LOBE_DISTORTION, MAX_SECOND_LOBE_DISTORTION);
  }
  auto curvePoint = [&](float angle, float &x, float &y) {
    float warpedAngle = angle + angularWarp * sin(ANGULAR_WARP_FREQUENCY * angle + phase);
    float radialScale = 1.0f
      + radialVariation * sin(radialFrequency * angle + phase);
    y = radiusY * (figureEight ? FIGURE_EIGHT_HEIGHT * sin(2.0f * warpedAngle) : sin(warpedAngle))
      * radialScale * (1.0f + lobeVariation * sin(warpedAngle - phase));
    x = radiusX * cos(warpedAngle) * radialScale + shear * y;
    if (figureEight) {
      // Blend across the crossing so unequal lobes still join smoothly.
      float lobeAxis = cos(warpedAngle);
      float blend = 0.5f + 0.5f * lobeAxis;
      float scale = 1.0f + lobeBalance * lobeAxis;
      float stretch = 1.0f
        + blend * firstLobeDistortion * sin(FIRST_LOBE_DISTORTION_FREQUENCY * warpedAngle + phase)
        + (1.0f - blend) * secondLobeDistortion
          * sin(SECOND_LOBE_DISTORTION_FREQUENCY * warpedAngle - phase);
      float tilt = blend * firstLobeTilt + (1.0f - blend) * secondLobeTilt;
      float cosTilt = cos(tilt);
      float sinTilt = sin(tilt);
      float localX = x * scale * stretch;
      float localY = y * scale * (2.0f - stretch);
      x = localX * cosTilt - localY * sinTilt;
      y = localX * sinTilt + localY * cosTilt;
    }
  };
  float initialX, initialY;
  curvePoint(initialAngle, initialX, initialY);
  float driftX = randomFloat(-MAX_CURVE_DRIFT, MAX_CURVE_DRIFT) * radiusX;
  float driftY = randomFloat(-MAX_CURVE_DRIFT, MAX_CURVE_DRIFT) * radiusX;
  float tempo = randomFloat(MIN_CURVE_TEMPO, MAX_CURVE_TEMPO);
  int startX = currentX;
  int startY = currentY;
  auto curvePosition = [&](float t, int &px, int &py) {
    float angle = initialAngle + direction * 2.0f * PI_F * turns * t;
    float x, y;
    curvePoint(angle, x, y);
    x -= initialX;
    y -= initialY;
    px = boundedCurveCoordinate(
      x * cosRotation - y * sinRotation + driftX * t, startX, SCREEN_WIDTH - 1
    );
    py = boundedCurveCoordinate(
      x * sinRotation + y * cosRotation + driftY * t, startY, SCREEN_HEIGHT - 1
    );
  };
  if (duration < SMALL_MOVEMENT_MIN_DURATION) {
    // Use the visible radius: even a long loop can occupy a tiny area.
    int minX = startX, maxX = startX;
    int minY = startY, maxY = startY;
    for (int i = 1; i <= CURVE_FOOTPRINT_SAMPLES; i++) {
      int x, y;
      curvePosition(i / (float)CURVE_FOOTPRINT_SAMPLES, x, y);
      minX = min(minX, x);
      maxX = max(maxX, x);
      minY = min(minY, y);
      maxY = max(maxY, y);
    }
    float radius = 0.5f * max(maxX - minX, maxY - minY);
    duration = limitSmallMovementSpeed(duration, radius);
  }
  if (duration > remainingTime(setupStarted, budget)) return false;
  unsigned long started = millis();

  while (true) {
    unsigned long frameStarted = millis();
    unsigned long elapsed = frameStarted - started;
    float time = elapsed >= duration ? 1.0f : (float)elapsed / duration;
    float t = smoothProgress(time, tempo);
    int px, py;
    curvePosition(t, px, py);
    sendPosition(px, py, -1);
    if (elapsed >= duration) break;
    paceFrame(frameStarted, started, duration);
  }
  return true;
}

bool moveIdleGesture(unsigned long budget) {
  int style = random(0, 100);
  if (style >= SMALL_REACH_PERCENT + LARGE_REACH_PERCENT && curveRoom() >= MIN_CURVE_ROOM) {
    float sizeMultiplier = randomFloat(MIN_GESTURE_SIZE_MULTIPLIER,
                                       MAX_GESTURE_SIZE_MULTIPLIER);
    return moveIdleCurve(budget, style >= 100 - FIGURE_EIGHT_PERCENT,
                         style < SMALL_REACH_PERCENT + LARGE_REACH_PERCENT + ARC_PERCENT,
                         sizeMultiplier);
  }

  float heading = randomFloat(0.0f, 2.0f * PI_F);
  float radius = style < SMALL_REACH_PERCENT
    ? randomFloat(MIN_SMALL_REACH_RADIUS, MAX_SMALL_REACH_RADIUS)
    : randomFloat(MIN_LARGE_REACH_RADIUS, MAX_LARGE_REACH_RADIUS);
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
  float minimumSize = min(MIN_GESTURE_SIZE_MULTIPLIER, maximumSize);
  float sizeMultiplier = randomFloat(minimumSize, maximumSize);
  x = currentX + (int)round(dx * sizeMultiplier);
  y = currentY + (int)round(dy * sizeMultiplier);
  dx = x - currentX;
  dy = y - currentY;
  float distance = sqrt(dx * dx + dy * dy);
  unsigned long duration = movementDuration(distance, REACH_PACE, false);
  if (duration > budget) return false;
  moveSegment(x, y, duration, randomFloat(MIN_IDLE_SWAY, MAX_IDLE_SWAY) * sizeMultiplier, -1, true);
  return true;
}

unsigned long tapIdleKey(char key) {
  unsigned long hold = randomPause(MIN_IDLE_KEY_HOLD, MAX_IDLE_KEY_HOLD);
  Keyboard.press(key);
  unsigned long pressedAt = millis();
  delay(hold);
  Keyboard.release(key);
  return pressedAt;
}

void advanceIUSequence() {
  switch (iuPhase) {
    case IUPhase::Idle:
      tapIdleKey('i');
      iuPhase = random(0, 100) < IU_WITH_U_PERCENT ? IUPhase::FirstU : IUPhase::ClosingI;
      break;
    case IUPhase::FirstU:
      tapIdleKey('u');
      iuPhase = IUPhase::SecondU;
      break;
    case IUPhase::SecondU:
      tapIdleKey('u');
      iuPhase = IUPhase::ClosingI;
      break;
    case IUPhase::ClosingI:
      tapIdleKey('i');
      iuPhase = IUPhase::Idle;
      break;
  }
}

void tapCVBSequence(int count, unsigned long repeatDelay) {
  char keys[] = {'c', 'v', 'b'};
  unsigned long lastPressed = 0;
  for (int i = 0; i < count; ++i) {
    int next = random(i, sizeof(keys));
    char key = keys[next];
    keys[next] = keys[i];
    keys[i] = key;
    if (i > 0) delay(randomPause(MIN_CVB_KEY_GAP, MAX_CVB_KEY_GAP));
    lastPressed = tapIdleKey(key);
  }
  delay(remainingTime(lastPressed, repeatDelay));
  tapIdleKey(keys[count - 1]);
}

bool maybeTapPPair(unsigned long started, unsigned long waitTime) {
  if (!P_PAIR_ENABLED) return false;
  if (cyclesUntilPPair > 0 && --cyclesUntilPPair > 0) return false;

  unsigned long lead = randomPause(MIN_IDLE_KEY_LEAD, MAX_IDLE_KEY_LEAD);
  unsigned long repeatDelay = randomPause(MIN_P_REPEAT_DELAY, MAX_P_REPEAT_DELAY);
  // Keep the pair due if this wait is too short to finish both taps.
  if (remainingTime(started, waitTime) < lead + repeatDelay + MAX_IDLE_KEY_HOLD) return false;

  delay(lead);
  unsigned long pressedAt = tapIdleKey('p');
  delay(remainingTime(pressedAt, repeatDelay));
  tapIdleKey('p');
  cyclesUntilPPair = random(MIN_CYCLES_PER_P_PAIR, MAX_CYCLES_PER_P_PAIR + 1L);
  return true;
}

void maybeTapIdleKeys(unsigned long started, unsigned long waitTime) {
  if (maybeTapPPair(started, waitTime)) return;
  if (IU_START_PERCENT == 0 && CVB_SEQUENCE_PERCENT == 0) return;

  int choice = random(0, 100);
  bool cvb = choice < CVB_SEQUENCE_PERCENT;
  if (!cvb && iuPhase == IUPhase::Idle && choice >= CVB_SEQUENCE_PERCENT + IU_START_PERCENT) return;

  unsigned long lead = randomPause(MIN_IDLE_KEY_LEAD, MAX_IDLE_KEY_LEAD);
  if (cvb) {
    int count = random(MIN_CVB_KEYS, MAX_CVB_KEYS + 1);
    unsigned long repeatDelay = randomPause(MIN_CVB_REPEAT_DELAY, MAX_CVB_REPEAT_DELAY);
    // Reserve room for the entire burst, including the final key's repeat.
    unsigned long needed = lead + (count - 1) * (MAX_IDLE_KEY_HOLD + MAX_CVB_KEY_GAP)
      + repeatDelay + MAX_IDLE_KEY_HOLD;
    if (remainingTime(started, waitTime) < needed) return;
    delay(lead);
    tapCVBSequence(count, repeatDelay);
  } else if (remainingTime(started, waitTime) >= lead + MAX_IDLE_KEY_HOLD) {
    delay(lead);
    advanceIUSequence();
  }
}

// Keyboard taps and mouse wandering share the existing inter-drag wait budget.
void waitWithWandering() {
  unsigned long waitTime = randomPause(MIN_WAIT, MAX_WAIT);
  bool wander = random(0, 100) < IDLE_MOVEMENT_PERCENT;
  unsigned long started = millis();
  maybeTapIdleKeys(started, waitTime);
  if (!wander) {
    delay(remainingTime(started, waitTime));
    return;
  }

  unsigned long nextBurst = randomPause(MIN_FIRST_BURST_DELAY, MAX_FIRST_BURST_DELAY);

  while (true) {
    unsigned long remaining = remainingTime(started, waitTime);
    if (remaining == 0UL) break;
    unsigned long elapsed = millis() - started;
    if (elapsed >= nextBurst && remaining > MIN_IDLE_GESTURE_BUDGET) {
      int moves = random(MIN_GESTURES_PER_BURST, MAX_GESTURES_PER_BURST + 1);
      for (int i = 0; i < moves; i++) {
        remaining = remainingTime(started, waitTime);
        // Reserve time for curve setup and the last HID report.
        if (remaining <= MIN_IDLE_GESTURE_BUDGET
            || !moveIdleGesture(remaining - IDLE_GESTURE_RESERVE)) break;
        unsigned long pause = randomPause(MIN_GESTURE_PAUSE, MAX_GESTURE_PAUSE);
        remaining = remainingTime(started, waitTime);
        delay(min(pause, remaining));
      }
      nextBurst = millis() - started + randomPause(MIN_BURST_DELAY, MAX_BURST_DELAY);
    } else {
      delay(min(IDLE_POLL_INTERVAL, remaining));
    }
  }
}

// ==========================================
// DRAG OPERATION
// ==========================================

void dragTo(int targetX, int targetY) {

  // Press CTRL
  Keyboard.press(KEY_LEFT_CTRL);

  delay(randomPause(MIN_CTRL_LEAD, MAX_CTRL_LEAD));

  // Press left mouse button
  Mouse.press(MOUSE_LEFT);

  delay(randomPause(MIN_MOUSE_LEAD, MAX_MOUSE_LEAD));

  // Move while both buttons are held
  moveHuman(targetX, targetY, -1, true);

  delay(randomPause(MIN_MOUSE_RELEASE_DELAY, MAX_MOUSE_RELEASE_DELAY));

  // Release mouse first
  Mouse.release(MOUSE_LEFT);

  delay(randomPause(MIN_CTRL_RELEASE_DELAY, MAX_CTRL_RELEASE_DELAY));

  // Release CTRL
  Keyboard.release(KEY_LEFT_CTRL);
}

// ==========================================
// CAMERA SWEEP AND RETURN
// ==========================================

void dragCameraTo(int targetX, int targetY, float bend, unsigned long duration, bool returning) {
  int startX = cameraX;
  int startY = cameraY;
  unsigned long buttonPause = randomPause(MIN_CAMERA_BUTTON_PAUSE, MAX_CAMERA_BUTTON_PAUSE);
  if (returning) buttonPause = max(buttonPause, CAMERA_RETURN_CAPTURE_DELAY);

  Mouse.press(MOUSE_RIGHT);
  delay(buttonPause);

  unsigned long started = millis();
  while (true) {
    unsigned long frameStarted = millis();
    unsigned long elapsed = frameStarted - started;
    if (elapsed >= duration) break;

    float t = smoothProgress((float)elapsed / duration, 1.0f);
    int x = (int)round(startX + (targetX - startX) * t);
    int y = (int)round(startY + (targetY - startY) * t + bend * (4.0f * t * (1.0f - t)));
    sendRelativePosition(x, y, cameraX, cameraY);
    paceFrame(frameStarted, started, duration);
  }
  sendRelativePosition(targetX, targetY, cameraX, cameraY);
  delay(randomPause(MIN_CAMERA_BUTTON_PAUSE, MAX_CAMERA_BUTTON_PAUSE));
  Mouse.release(MOUSE_RIGHT);

  if (CAMERA_TRACE_ENABLED && Serial) {
    Serial.print(returning ? F("camera return") : F("camera sweep"));
    Serial.print(F(" released at ms="));
    Serial.print(millis());
    Serial.print(F(" commanded dx="));
    Serial.print(cameraX - startX);
    Serial.print(F(" dy="));
    Serial.println(cameraY - startY);
  }
}

int randomCameraRestOffset(int sweep) {
  long magnitude = abs(sweep);
  int minimum = (magnitude * MIN_CAMERA_REST_PERCENT + 99) / 100;
  int maximum = magnitude * MAX_CAMERA_REST_PERCENT / 100;
  if (minimum > maximum) return 0; // No whole HID count fits this range.
  int offset = random(minimum, maximum + 1);
  return random(0, 2) == 0 ? -offset : offset;
}

void maybeSweepCamera() {
  if (!CAMERA_SWEEP_ENABLED) return;
  if (dragsUntilCameraSweep == 0) {
    dragsUntilCameraSweep = random(MIN_DRAGS_PER_CAMERA_SWEEP, MAX_DRAGS_PER_CAMERA_SWEEP + 1L);
  }
  if (--dragsUntilCameraSweep != 0) return;

  int targetX = random(MIN_CAMERA_SWEEP_X, MAX_CAMERA_SWEEP_X + 1);
  int targetY = random(MIN_CAMERA_SWEEP_Y, MAX_CAMERA_SWEEP_Y + 1);
  if (random(0, 2) == 0) targetX = -targetX;
  if (random(0, 2) == 0) targetY = -targetY;
  float bend = abs(targetY - cameraY) * randomFloat(MIN_CAMERA_ARC_BEND, MAX_CAMERA_ARC_BEND);
  if (random(0, 2) == 0) bend = -bend;
  int restX = randomCameraRestOffset(targetX);
  int restY = randomCameraRestOffset(targetY);
  unsigned long duration = randomPause(MIN_CAMERA_MOVE_DURATION, MAX_CAMERA_MOVE_DURATION);

  // Complete both holds before starting the normal inter-drag wait.
  dragCameraTo(targetX, targetY, bend, duration, false);
  delay(randomPause(MIN_CAMERA_TURNAROUND_DELAY, MAX_CAMERA_TURNAROUND_DELAY));
  dragCameraTo(restX, restY, bend, duration, true);
  delay(CAMERA_SETTLE_DELAY);
}

// ==========================================
// MAIN AUTOMATION CYCLE
// ==========================================

void runCycle() {
  if (paceCyclesLeft == 0) {
    paceGoal = randomFloat(MIN_CYCLE_PACE, MAX_CYCLE_PACE);
    paceCyclesLeft = random(MIN_PACE_CYCLES, MAX_PACE_CYCLES + 1);
  }
  cyclePace += (paceGoal - cyclePace) * PACE_SMOOTHING;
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
  delay(randomPause(MIN_PRE_DRAG_PAUSE, MAX_PRE_DRAG_PAUSE));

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
  maybeSweepCamera();

  waitWithWandering();
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Mouse.begin();
  Keyboard.begin();
  if (CAMERA_TRACE_ENABLED) Serial.begin(115200);

  // Initialize random number generator
  randomSeed(analogRead(A0) + micros());
  cyclePace = randomFloat(MIN_INITIAL_PACE, MAX_INITIAL_PACE);
  paceGoal = cyclePace;
  paceCyclesLeft = random(MIN_PACE_CYCLES, MAX_PACE_CYCLES + 1);
  if (P_PAIR_ENABLED) {
    cyclesUntilPPair = random(MIN_CYCLES_PER_P_PAIR, MAX_CYCLES_PER_P_PAIR + 1L);
  }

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