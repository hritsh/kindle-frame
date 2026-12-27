// Physical buttons: the power key and the Kindle Voyage's PagePress bezel
// sensors. These live on separate evdev devices from the touchscreen.
#ifndef DRAWMORE_BUTTONS_H
#define DRAWMORE_BUTTONS_H

#include <stdbool.h>

#define BUTTONS_MAX 8

typedef enum {
	BTN_NONE,
	BTN_QUIT,  // power button -> exit the app
	BTN_PREV,  // "back" bezel sensor -> previous page
	BTN_NEXT,  // "forward" bezel sensor -> next page
} button_action_t;

typedef struct {
	int fd[BUTTONS_MAX];
	int n;
} buttons_t;

// Opens (and exclusively grabs) every evdev key device except the touchscreen,
// so the power button and the page-turn sensors don't leak to the framework.
void buttons_open(buttons_t *b);
void buttons_close(buttons_t *b);

// Drains all pending events on fd and returns the last mapped action.
button_action_t buttons_read(int fd);

#endif
