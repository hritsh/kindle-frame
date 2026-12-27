# kindle frame

a photo frame app for a jailbroken kindle.

<img src="screenshots/kindle-frame.png" alt="nasa's earthrise photo on the kindle, then in dots with the controls open" width="640">

for when i'm not drawing on it with [kindle paint](https://github.com/hritsh/kindle-paint). you point it at a folder of photos and it goes through them. e-ink doesn't use any power to keep a picture up, so it's a good thing to do with an old kindle.

## what it does

- plays a folder of jpgs, pngs, bmps or gifs, in order or shuffled, and remembers the folder
- brightness, contrast and how many greys it uses, changed live while you look at the photo
- styles: normal, poster, sketch, dots, pixels and duotone
- fit, fill or stretch, and rotate
- can print the date the photo was taken in the corner, like an old digital camera
- lock puts a frame around the photo and sends the kindle to sleep with it still on the screen

## controls

- tap the middle of the photo to show or hide the controls
- tap the left or right side for the previous or next photo. the page buttons do the same
- the power button locks it. any button or a tap wakes it up
- the door icon quits

settings are saved in `kindle-frame/config` on the kindle's drive.

## install

you need a jailbroken kindle with [kual](https://www.mobileread.com/forums/showthread.php?t=203326). i've only tried it on a voyage.

1. download `kindle-frame.zip` from [releases](../../releases)
2. plug the kindle in and unzip it into the `extensions` folder, so you have `extensions/kindleframe/`
3. put some photos on it, `photos/` is where it looks first
4. unplug it, open kual and pick kindle frame

## how it works

[stb_image](https://github.com/nothings/stb) opens the photo. then it gets rotated, scaled, adjusted, styled and dithered down to the greys the screen can show, and [fbink](https://github.com/NiLuJe/FBInk) puts it on the screen.

like kindle paint, it pauses the kindle's own interface (`cvm`) while it's open and grabs the touchscreen and buttons for itself. the launch script wakes everything back up when it exits, even if the app crashed.

## build it

same as kindle paint: it needs [koxtoolchain](https://github.com/koreader/koxtoolchain), which is x86 linux only, so on a mac you need docker.

```sh
git clone --recursive https://github.com/hritsh/kindle-frame.git
cd kindle-frame

docker run -d --platform linux/amd64 --name kbuild -v "$PWD":/work -w /work debian:bookworm-slim sleep infinity
docker exec kbuild bash -c 'apt-get update && apt-get install -y make wget git ca-certificates'
docker exec kbuild bash -c 'cd /tmp && wget -q https://github.com/koreader/koxtoolchain/releases/download/2025.05/kindlepw2.tar.gz && tar xzf kindlepw2.tar.gz -C /opt'
docker exec kbuild bash -c 'export PATH=/opt/x-tools/arm-kindlepw2-linux-gnueabi/bin:$PATH; make install-tree CROSS_TC=arm-kindlepw2-linux-gnueabi'
```

then copy `kual/kindleframe/` to `extensions/` on the kindle.

## credits

[fbink](https://github.com/NiLuJe/FBInk) and [koxtoolchain](https://github.com/koreader/koxtoolchain) by niluje, and [stb](https://github.com/nothings/stb) for opening and resizing photos.

gplv3, because fbink is.
