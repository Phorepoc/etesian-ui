<h1 align="center">Etesian</h1>

<p align="center">A second home for Symbian^3: home screen, lock screen and seven applications of its own, in a design language that started with the Nokia N9.</p>

<p align="center">
  <img src=".github/readme/lock.png" width="200" alt="The lock screen: the time large and thin, the next appointment, three missed calls and three new messages">
  <img src=".github/readme/home.png" width="200" alt="The home screen: a grid of applications on black">
  <img src=".github/readme/open.png" width="200" alt="The open applications side by side, each as it looks now: Clock, Calendar, Contacts and Calculator">
  <img src=".github/readme/events.png" width="200" alt="The Events page: missed calls and whole text messages, the day's appointments below">
</p>

Home has three pages: **Events**, **Applications** and **Open apps**. Swipe sideways to change between them, and swipe in from the edge of the display to leave an application. There is no home button to look for.

Etesian follows the [Etesian Design Language](https://github.com/Etesian-design/design), and the applications made for Symbian^3 keep running next to its own.

- **Open apps** shows every running application as it looks. With the ALFRED renderer the pictures are live, so the clock ticks while you look at it. Touch one to go back to it, hold one to close it.
- **Events** has the missed calls, the text messages in full, the day's appointments, the weather and new stories from the sites you follow.
- **The lock screen** shows the time, the next appointment and what is waiting.

## Its applications

<table>
  <tr>
    <td><img src=".github/readme/phone.png" width="180" alt="Phone: the keypad and the green call button"></td>
    <td><img src=".github/readme/contacts.png" width="180" alt="Contacts: the list with a search field"></td>
    <td><img src=".github/readme/calendar.png" width="180" alt="Calendar: the month, and the entries of the chosen day below"></td>
    <td><img src=".github/readme/feeds.png" width="180" alt="Feeds: the newest stories of all sites"></td>
  </tr>
  <tr>
    <td align="center"><b>Phone</b><br><sub>Keypad and calls</sub></td>
    <td align="center"><b>Contacts</b><br><sub>Search, pictures, favourites</sub></td>
    <td align="center"><b>Calendar</b><br><sub>Month, week, list, to-dos</sub></td>
    <td align="center"><b>Feeds</b><br><sub>The news of the sites you choose</sub></td>
  </tr>
  <tr>
    <td><img src=".github/readme/clock.png" width="180" alt="Clock: an analogue clock with the alarms below"></td>
    <td><img src=".github/readme/calculator.png" width="180" alt="Calculator: large digits, the result in orange"></td>
    <td><img src=".github/readme/messages.png" width="180" alt="Messages: two conversations with unread texts"></td>
    <td><img src=".github/readme/contact.png" width="180" alt="A contact: call, write a message or an e-mail"></td>
  </tr>
  <tr>
    <td align="center"><b>Clock</b><br><sub>Alarms and world time</sub></td>
    <td align="center"><b>Calculator</b><br><sub>Large keys, no clutter</sub></td>
    <td align="center"><b>Messages</b><br><sub>Texts as conversations</sub></td>
    <td align="center"><b>A contact</b><br><sub>Call, text or mail</sub></td>
  </tr>
</table>

The pictures were taken on a phone at its native resolution, which is a choice in the developer menu of Phorepoc OS.

## Get it

Open **Catalogue** on [Phorepoc OS](https://github.com/Phorepoc), install **Etesian**, then open the **Etesian shell** application, pick Etesian and restart. There are packages for ARM phones and for PCs, 32 and 64 bit; the files are also under [Releases](https://github.com/Phorepoc/etesian-ui/releases/latest).

You can always go back:

- Pick Symbian^3 in the same application. The theme you had before comes back with it.
- If Etesian does not start twice in a row, the phone starts Symbian^3 by itself.
- Removing the package removes the shell, even while it is running.

The look comes from the [Etesian theme](https://github.com/Phorepoc/etesian-theme), which Phorepoc OS already carries. On other phones install the "Etesian theme" package first.

## Build

The pdk's package.yml does this from `package.conf`, and `release.yml` publishes one package per architecture:

    PHOREPOC_PDK=<pdk> PHOREPOC_BUILD=<out> bash recipes/sis.sh

## Licence

AGPL-3.0-only (`LICENSE`), with the additional terms of `ADDITIONAL-TERMS.md`. This shell is Phorepoc's implementation of the [Etesian Design Language](https://github.com/Etesian-design/design) shell and carries the same terms as the upstream: the section 7(b) attribution "Etesian, founded by Kyriakos Bompotis", which must stay in the `NOTICE` and wherever a derived work shows its legal notices; section 7(e), the Etesian names and logos (`TRADEMARKS.md`); and the Phorepoc exception, under which the Phorepoc images and packages use it. Anyone else uses it under the AGPL. The SIS installs `LICENSES/` and `NOTICE` in `\resource\etesian\ui\licences\`.
