// Access the platform's window/input state without replicating its private layout.
#include "rcore.c"

unsigned int brl_flags(void) { return CORE.Window.flags; }
Matrix brl_screen_scale(void) { return CORE.Window.screenScale; }
void brl_event_waiting(bool enabled) { CORE.Window.eventWaiting = enabled; }

typedef struct {
    int screen_width, screen_height, render_width, render_height;
    int target_width, target_height;
    bool offscreen;
} Dimensions;

Dimensions brl_dimensions(void) {
    return (Dimensions){
        CORE.Window.screen.width, CORE.Window.screen.height,
        CORE.Window.render.width, CORE.Window.render.height,
        CORE.Window.currentFbo.width, CORE.Window.currentFbo.height,
        CORE.Window.usingFbo
    };
}

void brl_target(int width, int height, bool offscreen) {
    CORE.Window.currentFbo = (Size){ width, height };
    CORE.Window.usingFbo = offscreen;
}

void brl_viewport(int width, int height) { SetupViewport(width, height); }

typedef struct { double previous, update, frame, target; } FrameClock;

FrameClock brl_clock(void) {
    return (FrameClock){CORE.Time.previous, CORE.Time.update, CORE.Time.frame, CORE.Time.target};
}

void brl_set_clock(FrameClock t, double draw) {
    CORE.Time.current = CORE.Time.previous = t.previous;
    CORE.Time.update = t.update;
    CORE.Time.draw = draw;
    CORE.Time.frame = t.frame;
    CORE.Time.target = t.target;
}

void brl_touch_events(void) {
    GESTURES.input.pointCount = CORE.Input.Touch.pointCount;
    for (int i = 0; i < MAX_TOUCH_POINTS; i++) {
        GESTURES.input.pointId[i] = CORE.Input.Touch.pointId[i];
        GESTURES.input.touchState[i] = CORE.Input.Touch.currentTouchState[i];
        Vector2 p = CORE.Input.Touch.currentPosition[i];
        GESTURES.input.position[i] = (Vector2){p.x / CORE.Window.screen.width, p.y / CORE.Window.screen.height};
        if (CORE.Input.Touch.currentTouchState[i] == 2) CORE.Input.Touch.currentTouchState[i] = 1;
    }
}

void brl_advance_frame(void) { CORE.Time.frameCounter++; }
int brl_next_screenshot(void) { return screenshotCounter++; }

// Encode the raw states independently so Blood can handle transitions and
// mouse/touch emulation consistently with keyboard and gamepad events.
typedef struct { unsigned char now, before, repeat, touch, previous_touch; } ButtonState;

ButtonState brl_key(int key) {
    if (key <= 0 || key >= MAX_KEYBOARD_KEYS) return (ButtonState){0};
    return (ButtonState){CORE.Input.Keyboard.currentKeyState[key],
                         CORE.Input.Keyboard.previousKeyState[key],
                         CORE.Input.Keyboard.keyRepeatInFrame[key], 0, 0};
}

ButtonState brl_mouse_button(int button) {
    if (button < 0 || button > MOUSE_BUTTON_BACK) return (ButtonState){0};
    return (ButtonState){CORE.Input.Mouse.currentButtonState[button],
                         CORE.Input.Mouse.previousButtonState[button], 0,
                         CORE.Input.Touch.currentTouchState[button],
                         CORE.Input.Touch.previousTouchState[button]};
}

ButtonState brl_pad_button(int pad, int button) {
    if (pad < 0 || pad >= MAX_GAMEPADS || button < 0 || button >= MAX_GAMEPAD_BUTTONS)
        return (ButtonState){0};
    return (ButtonState){CORE.Input.Gamepad.currentButtonState[pad][button],
                         CORE.Input.Gamepad.previousButtonState[pad][button], 0, 0, 0};
}

typedef struct { Vector2 position, previous, offset, scale; } MouseState;
MouseState brl_mouse(void) {
    return (MouseState){CORE.Input.Mouse.currentPosition, CORE.Input.Mouse.previousPosition,
                        CORE.Input.Mouse.offset, CORE.Input.Mouse.scale};
}

GesturesData brl_gestures(void) { return GESTURES; }
void brl_store_gestures(GesturesData state) { GESTURES = state; }
unsigned int brl_gesture_size(void) { return sizeof(GesturesData); }
Vector2 brl_touch_at(int i) { return CORE.Input.Touch.currentPosition[i]; }
int brl_touch_id(int i) { return CORE.Input.Touch.pointId[i]; }
float brl_gamepad_axis(int pad, int axis) { return CORE.Input.Gamepad.axisState[pad][axis]; }

#include "events.c"
#include "storage.c"

// Blood and internal asset loaders use the same generator, seeded at InitWindow.
typedef struct { uint32_t a, b, c, d; } RandomState;
RandomState brl_random_state(void) {
    return (RandomState){rprand_state[0], rprand_state[1], rprand_state[2], rprand_state[3]};
}
void brl_store_random(RandomState s) {
    rprand_state[0] = s.a; rprand_state[1] = s.b;
    rprand_state[2] = s.c; rprand_state[3] = s.d;
}

typedef struct {
    unsigned int index, count;
    float history[30], average, last;
} FpsHistory;

static FpsHistory fps;
FpsHistory brl_fps(void) { return fps; }
void brl_store_fps(FpsHistory s) { fps = s; }
const char *brl_base_path(void) { return CORE.Storage.basePath; }

#include <errno.h>
#include "window.c"
#include "rlgl.c"
