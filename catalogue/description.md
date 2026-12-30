Etesian is the Etesian design language (the N9's look, re-envisioned) as a second shell for the Symbian^3 UI.

It brings a home screen with events, applications and live views of the open applications, a lock screen, a status menu, and its own Phone, Contacts, Messages, Clock, Calculator and Calendar. They use the data of the standard applications, which stay installed and come back with the standard shell.

It installs on top of the standard UI and changes nothing in it. After installing, open the "Etesian shell" app, pick Etesian and restart. Pick the standard shell the same way to go back. If Etesian does not start, the phone falls back to the standard shell by itself.

Choosing the shell also switches to the Etesian theme (dark, with its own application icons and the Fira Sans typeface); switching back restores the theme that was set before. The theme is built into Phorepoc OS images. Removing the package removes the shell.

AGPL-3.0-only with additional terms (see NOTICE). The licences are installed in `\resource\etesian\ui\licences\`.
