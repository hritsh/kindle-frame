#!/bin/sh
# Launched by KUAL. Takes over the screen + touch from the Kindle framework for
# the slideshow, then restores everything on exit (power button quits the app).
cd "$(dirname "$0")" || exit 1

# Always bring the system back, even if the app crashes or is killed.
restore() {
	killall -cont cvm 2>/dev/null
	[ -n "$SS" ] && lipc-set-prop com.lab126.powerd preventScreenSaver "$SS" 2>/dev/null
	# cvm was paused mid-draw, so the home/KUAL screen only partially repaints
	# until you tap it. Relaunch the home booklet to force a full clean redraw.
	usleep 400000
	lipc-set-prop com.lab126.appmgrd start app://com.lab126.booklet.home 2>/dev/null
}
trap restore EXIT INT TERM

# Keep the e-ink screensaver from repainting over the slideshow.
SS=$(lipc-get-prop com.lab126.powerd preventScreenSaver 2>/dev/null)
lipc-set-prop com.lab126.powerd preventScreenSaver 1 2>/dev/null

# Pause the framework (cvm) so it stops drawing its UI and grabbing touch.
killall -stop cvm 2>/dev/null
usleep 500000

./bin/kindleframe
