// App layer shared by the Vita and host front ends: input, tabs, overlays, drawing, audio cues, settings, save.
#pragma once
#include <stdint.h>

enum {
  B_UP = 1 << 0, B_DOWN = 1 << 1, B_LEFT = 1 << 2, B_RIGHT = 1 << 3,
  B_CROSS = 1 << 4, B_CIRCLE = 1 << 5, B_TRIANGLE = 1 << 6, B_SQUARE = 1 << 7,
  B_L = 1 << 8, B_R = 1 << 9, B_START = 1 << 10, B_SELECT = 1 << 11,
};

typedef struct {
  uint32_t held;    // buttons down (the stick is folded into the d-pad bits by the front end)
  int touch;        // finger on the front screen
  float tx, ty;     // touch position in screen pixels (960x544)
} Input;

typedef struct {
  const char *dataDir;   // fonts/, music/, sfx/
  const char *saveDir;   // save.bin, settings.ini
  double (*wallclock)(void); // unix time in seconds (offline progress)
  void (*log)(const char *line);
  double (*tzoffset)(void);  // local time minus UTC in seconds (daily quests follow the local day), may be NULL
} AppConfig;

// front end statistics for the small corner display (fps, main-thread load in % of the frame budget,
// battery in %, -1 = unknown) and the frame rate the app asks for (30 or 60)
typedef struct { float fps, cpu; int battery, charging; } AppStats;

int app_init(const AppConfig *cfg);
void app_stats(const AppStats *s);
int app_target_fps(void);
void app_frame(const Input *in, double dt); // logic and draw list for one frame
void app_save(void);                         // write the save now (also done every few seconds)
const char *app_version(void);
