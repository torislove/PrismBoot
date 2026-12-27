#!/bin/bash
# Exercise the actual GRUB conditionals using shell stubs. No hardware writes.
set -e
cd "$(dirname "$0")/.."
grub-script-check maintenance.grub
set(){ for pair in "$@";do export "$pair";done; }
save_env(){ [[ $can_save == yes ]]; }
run(){
 default=normal;timeout=-1;timeout_style=menu
 . ./maintenance.grub
 [[ $default == "$1" && $timeout == "$2" ]]
}
can_save=yes
prism_os=windows;prism_left=3
run windows-choice 8
run windows-choice 8
run windows-choice 8
run normal -1
prism_os=ubuntu;prism_left=1
run 0 8
run normal -1
prism_os=linux;prism_left=1
run 0 8
run normal -1
prism_win_entry=osprober-win;prism_os=windows;prism_left=1
run osprober-win 8
run normal -1
unset prism_win_entry
prism_left=3
recordfail=1;run normal -1;unset recordfail
boot_once=true;run normal -1;unset boot_once
initrdfail=2;run normal -1;unset initrdfail
[[ $prism_left == 3 ]]
can_save=no;run normal -1
prism_left=99;can_save=yes;run normal -1
prism_left=1;prism_os=bad;run normal -1
echo 'Maintenance policy checks passed'
