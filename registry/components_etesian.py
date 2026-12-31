# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only

"""components_etesian -- the Etesian shell (merged into core's registry when this repository is a layer: PHOREPOC_ADAPTATIONS=<...>:<path to
etesian-ui>, see the pdk's tools/emitter/paths.py). Paths are relative to the merged OS tree.

  etesianlaunch  the shell's launcher exe (named in shell/etesian.txt): starts Home, rendezvouses, lives as long as Home
  etesianhome    the Etesian Home application (Applications view, rung E1), hidden from the app lists

Build:  phe component resources etesianhome && phe component build etesianlaunch etesianhome      Package: recipes/sis.sh
Both are `sis`: laid out RAM-loadable, installed to the package's drive by the SIS (not in any image).
"""
import os

from paths import OS_ROOT

_SRC = os.path.join(OS_ROOT, "src", "etesianhome")

COMPONENTS = {
    "etesianlaunch": dict(mmp=os.path.join(_SRC, "etesianlaunch.mmp"), sis=True),
    # + what a backup of the phone saves: the order of the icons, folders, the row of applications, widgets, the place of the weather
    "etesianhome": dict(mmp=os.path.join(_SRC, "etesianhome.mmp"), sis=True, flags=["-I", os.path.join(OS_ROOT, "inc"), "-I", os.path.join(OS_ROOT, "src", "phedevmenu")],
                        rom_data=["private\\e7016b50\\backup_registration.xml=" + os.path.join(_SRC, "data", "backup_registration.xml")]),
    # "Etesian shell": the visible app that chooses the shell for the next start (CenRep key 10), no Control Panel plug-in needed
    "etesianshell": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianshell", "etesianshell.mmp"), sis=True),
    # the sound of the start-up animation (shell/etesian.txt, bootend=)
    "etesianbootend": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianbootend", "etesianbootend.mmp"), sis=True),
    # the dialler: pilot of the shell-tagged apps
    "etesianphone": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianphone", "etesianphone.mmp"), sis=True),
    # the contacts
    "etesiancontacts": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesiancontacts", "etesiancontacts.mmp"), sis=True),
    # the text messages
    "etesianmessages": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianmessages", "etesianmessages.mmp"), sis=True),
    # the clock and its alarms; a backup saves the cities of the world clock
    "etesianclock": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianclock", "etesianclock.mmp"), sis=True,
                         rom_data=["private\\e7016b59\\backup_registration.xml=" + os.path.join(os.path.dirname(_SRC), "etesianclock", "data", "backup_registration.xml")]),
    # the calculator
    "etesiancalc": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesiancalc", "etesiancalc.mmp"), sis=True),
    # the calendar
    "etesiancalendar": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesiancalendar", "etesiancalendar.mmp"), sis=True),
    # the news of the sites somebody follows; a backup saves the feeds and their stories
    "etesianfeeds": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesianfeeds", "etesianfeeds.mmp"), sis=True,
                         rom_data=["private\\e7016b5d\\backup_registration.xml=" + os.path.join(os.path.dirname(_SRC), "etesianfeeds", "data", "backup_registration.xml")]),
    # a test utility (missed calls, messages and calendar entries for the Events page); not in the package
    "eteventstest": dict(mmp=os.path.join(os.path.dirname(_SRC), "eteventstest", "eteventstest.mmp"), sis=True),
    # a test utility (set the active theme by name from the Terminal); not in the package
    "etesiantheme": dict(mmp=os.path.join(os.path.dirname(_SRC), "etesiantheme", "etesiantheme.mmp"), sis=True),
}
