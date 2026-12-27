#include "buttons.h"

#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define BITS_PER_LONG (8 * (int) sizeof(long))

static int test_bit(const unsigned long *arr, int bit)
{
	return (arr[bit / BITS_PER_LONG] >> (bit % BITS_PER_LONG)) & 1UL;
}

void buttons_open(buttons_t *b)
{
	b->n = 0;
	char path[64];
	for (int i = 0; i < 32 && b->n < BUTTONS_MAX; ++i) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0)
			continue;

		unsigned long keybits[(KEY_MAX / BITS_PER_LONG) + 1];
		unsigned long absbits[(ABS_MAX / BITS_PER_LONG) + 1];
		memset(keybits, 0, sizeof(keybits));
		memset(absbits, 0, sizeof(absbits));

		bool has_key = ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0;
		ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits);
		bool is_touch = test_bit(absbits, ABS_MT_POSITION_X);

		// Keep only key devices that carry a button we care about, and never
		// the touchscreen (touch.c already owns/grabs that one).
		bool wanted = has_key && !is_touch &&
			(test_bit(keybits, KEY_POWER) ||
			 test_bit(keybits, KEY_PAGEUP) || test_bit(keybits, KEY_PAGEDOWN) ||
			 test_bit(keybits, KEY_LEFT) || test_bit(keybits, KEY_RIGHT) ||
			 test_bit(keybits, KEY_UP) || test_bit(keybits, KEY_DOWN) ||
			 test_bit(keybits, KEY_BACK) || test_bit(keybits, KEY_FORWARD));
		if (!wanted) {
			close(fd);
			continue;
		}
		// Grab exclusively so the power press exits us instead of sleeping the
		// device, and page presses don't reach the (paused) framework.
		ioctl(fd, EVIOCGRAB, (void *) 1);
		b->fd[b->n++] = fd;
	}
}

void buttons_close(buttons_t *b)
{
	for (int i = 0; i < b->n; ++i)
		close(b->fd[i]);
	b->n = 0;
}

button_action_t buttons_read(int fd)
{
	struct input_event ev;
	button_action_t act = BTN_NONE;
	while (read(fd, &ev, sizeof(ev)) == (ssize_t) sizeof(ev)) {
		if (ev.type != EV_KEY || ev.value != 1)  // key-press edges only
			continue;
		switch (ev.code) {
		case KEY_POWER:
			act = BTN_QUIT;
			break;
		case KEY_PAGEUP:
		case KEY_LEFT:
		case KEY_UP:
		case KEY_BACK:
			act = BTN_PREV;
			break;
		case KEY_PAGEDOWN:
		case KEY_RIGHT:
		case KEY_DOWN:
		case KEY_FORWARD:
			act = BTN_NEXT;
			break;
		default:
			break;
		}
	}
	return act;
}
