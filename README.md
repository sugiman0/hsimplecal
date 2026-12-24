# hsimplecal

A lightweight **Hijri calendar applet** for GTK3, written in C++ and modelled on
[gsimplecal](https://github.com/dmedvinsky/gsimplecal). Run it and a small
calendar pops up; run it again and it closes, so it fits a panel clock click or a
hotkey. (The "h" is for Hijri.)

* Umm al-Qura calendar, 1343–1500 AH, with the Gregorian dates alongside
* English, Arabic, Bengali or Turkish, with each language's own digits
* Manual day adjustment for your local moon sighting
* Optional world clocks and right-to-left layout
* Needs only GTK 3 to run

Umm al-Qura is a calculated calendar and can differ by a day from local moon
sighting. You can adjust for that, but follow your local announcement for
religious observances.

<p align="center">
  <img src="https://murena.io/apps/files_sharing/publicpreview/HdGZGxbDsPwa33j?file=/&fileId=773692021&x=2030&y=1248&a=true&etag=28be9901a5c88013388c49caf6402dcd" width="630" alt="Screenshot">
</p>

## Build

You need a C++17 compiler, `make`, `pkg-config` and the GTK 3 headers.

```sh
# Debian / Ubuntu
sudo apt install g++ make pkg-config libgtk-3-dev
# Fedora
sudo dnf install gcc-c++ make pkgconf-pkg-config gtk3-devel
# Arch Linux
sudo pacman -S --needed base-devel gtk3
# Void Linux
sudo xbps-install -S gcc make pkg-config gtk+3-devel
```

```sh
make                  # builds ./hsimplecal
sudo make install     # installs to /usr/local (change with PREFIX=/usr)
sudo make uninstall
```

## Usage

```sh
hsimplecal               # show the calendar, or close it if it is open
hsimplecal next_month    # show the next month in the open calendar
hsimplecal prev_month    # show the previous month
```

Bind it to your panel clock or to a key:

```sh
clock_lclick_command = hsimplecal     # tint2 (tint2rc)
bindsym $mod+c exec hsimplecal        # i3 (config)
```

In the calendar, the arrow keys move between days, `n` / `p` change the month,
`g` returns to today and `Esc` closes it.

To configure it, start from the commented example:

```sh
mkdir -p ~/.config/hsimplecal
cp config.example ~/.config/hsimplecal/config
```

If a month started on a different day where you are, shift the Hijri date with
`hijri_offset` (from -2 to 2). Use `-1` if it started a day later than in Umm
al-Qura, `1` if a day earlier:

```ini
hijri_offset = -1
```

For Arabic with a right-to-left layout, set these two lines (the `ar_SA.UTF-8`
locale must be enabled on your system):

```ini
hijri_lang = ar
force_lang = ar_SA.UTF-8
```

All options and keys are described in the manual page: `man hsimplecal` after
installing, or `man -l doc/hsimplecal.1` from the source tree.

## Credits

* [hijridate](https://github.com/dralshehri/hijridate) by Mohammed Alshehri
  (MIT): the Umm al-Qura data and the month and day names, compiled into the
  program (`third_party/LICENSE-hijridate`).
* [gsimplecal](https://github.com/dmedvinsky/gsimplecal) by Dmitry Medvinsky
  (BSD-3-Clause): the behaviour, command line and configuration format.

hsimplecal is released under the MIT License, see [`LICENSE`](LICENSE).
