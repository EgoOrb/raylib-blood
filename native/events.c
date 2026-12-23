// Included by core.c. The automation code takes one snapshot per recorded
// frame and only writes the snapshot back when playing an input event.
typedef __typeof__(CORE.Input) InputState;
InputState brl_input(void) { return CORE.Input; }
void brl_store_input(InputState input) { CORE.Input = input; }
unsigned int brl_input_size(void) { return sizeof(InputState); }

bool brl_recording(void) { return automationEventRecording; }
unsigned int brl_frame(void) { return CORE.Time.frameCounter; }
void brl_request_close(void) { CORE.Window.shouldClose = true; }
void brl_event_sink(AutomationEventList *list) {
    currentEventList = list;
    if (!list) automationEventRecording = false;
}
// raylib retains currentEventList. Never point it into a borrowed Blood slice.
static AutomationEvent recorded[16384];
static AutomationEventList capture;
static uint64_t session;
uint64_t brl_recording_begin(const AutomationEvent *events, size_t count) {
    brl_event_sink(NULL);
    const size_t capacity = sizeof recorded / sizeof *recorded;
    if (count > capacity) count = capacity;
    if (count) memcpy(recorded, events, count * sizeof *events);
    capture = (AutomationEventList){ capacity, count, recorded };
    brl_event_sink(&capture);
    return ++session;
}
unsigned int brl_recording_count(uint64_t id) {
    return id == session && currentEventList == &capture ? capture.count : 0;
}
void brl_recording_end(uint64_t id, AutomationEvent *out, size_t count) {
    if (id != session || currentEventList != &capture) return;
    brl_event_sink(NULL);
    if (count && count <= capture.count) memcpy(out, recorded, count * sizeof *out);
}
void brl_store_event(AutomationEvent event) {
    if (currentEventList && currentEventList->events && currentEventList->count < currentEventList->capacity)
        currentEventList->events[currentEventList->count++] = event;
}

typedef struct { int items[16]; int count; } InputQueue;
_Static_assert(MAX_KEY_PRESSED_QUEUE == 16 && MAX_CHAR_PRESSED_QUEUE == 16, "Queue size changed");
InputQueue brl_queue(bool chars) {
    InputQueue result;
    memcpy(result.items, chars ? CORE.Input.Keyboard.charPressedQueue : CORE.Input.Keyboard.keyPressedQueue, sizeof result.items);
    result.count = chars ? CORE.Input.Keyboard.charPressedQueueCount : CORE.Input.Keyboard.keyPressedQueueCount;
    return result;
}
void brl_store_queue(bool chars, InputQueue queue) {
    memcpy(chars ? CORE.Input.Keyboard.charPressedQueue : CORE.Input.Keyboard.keyPressedQueue, queue.items, sizeof queue.items);
    if (chars) CORE.Input.Keyboard.charPressedQueueCount = queue.count;
    else CORE.Input.Keyboard.keyPressedQueueCount = queue.count;
}
