# Etesian shell

A second shell for the Symbian^3 UI in the [Etesian](https://github.com/etesian-design/design) design language (the N9's look, re-envisioned). It installs on top of the standard UI (Catalogue: `etesian-ui`) and nothing in the phone needs it.

## What it brings

- **Home** with three pages side by side: the events (missed calls, messages, the calendar, weather), the applications, and the open applications. A fourth page for widgets can be turned on. The applications can be searched, arranged and put into folders.
- **Open applications** show themselves as they are at that moment: what moves in them moves in their cards too. That needs the ALFRED renderer; with the other one the cards are still pictures.
- **Lock screen** with the time, notifications and the music that plays; a clock on the dimmed display while the phone is charging (off by default).
- **Status menu** with profile, volume, brightness and switches for Bluetooth, mobile data (on, off, or programs ask first), flight mode and the turning of the screen. A volume bar, a power menu with the emergency call, and a banner for what is new, from which a message can be answered.
- **Single hand mode** makes the picture smaller and puts it in a corner within reach of the thumb. A tap beside it moves it to the nearest corner, two taps or locking the phone end it. The switch is only there on phones whose display can do this.
- **Its own Phone, Contacts, Messages, Clock, Calculator and Calendar.** They work with the data of the standard applications, which stay installed; the standard Clock, Calculator and Calendar are not shown while Etesian is active. The Clock has alarms and a world clock, the Calendar month, week, coming days and to-dos.
- It runs at the display's own resolution where the system is set to that, upright and on its side, and with keys as well as with a finger.

## Using it

- Open the **Etesian shell** app, pick Etesian and restart. Pick Symbian^3 the same way to go back. The other settings of the shell are in the same place.
- If Etesian does not start twice in a row, the phone falls back to Symbian^3 by itself.
- Choosing the shell activates the **Etesian theme** and switching back restores the theme that was set before. The theme and its typeface (Fira Sans) are not part of this package: the Phorepoc OS images carry them ([etesian-theme](https://github.com/Phorepoc/etesian-theme), built into the ROM); on other phones the "Etesian theme" package has to be installed first.
- While Etesian is chosen, the phone starts with the Etesian start-up animation and its sound, at the volume of the active profile's ringing tone (a silent profile has none). Phorepoc's own animation comes back with Symbian^3.
- Removing the package removes the shell, also while Etesian is running (the phone then shows Symbian^3); switching back first is still the tidy way.

## Building

The pdk's package.yml builds it from `package.conf`; `release.yml` publishes one package per architecture:

    PHOREPOC_PDK=<pdk> PHOREPOC_BUILD=<out> bash recipes/sis.sh

## Licence

AGPL-3.0-only (`LICENSE`), with the additional terms of `ADDITIONAL-TERMS.md`. This shell is Phorepoc's implementation of the [Etesian Design Language](https://github.com/Etesian-design/design) shell and carries the same terms as the upstream: the section 7(b) attribution "Etesian, founded by Kyriakos Bompotis", which must stay in the `NOTICE` and wherever a derived work shows its legal notices; section 7(e), the Etesian names and logos (`TRADEMARKS.md`); and the Phorepoc exception, under which the Phorepoc images and packages use it. Anyone else uses it under the AGPL. The SIS installs `LICENSES/` and `NOTICE` in `\resource\etesian\ui\licences\`.
