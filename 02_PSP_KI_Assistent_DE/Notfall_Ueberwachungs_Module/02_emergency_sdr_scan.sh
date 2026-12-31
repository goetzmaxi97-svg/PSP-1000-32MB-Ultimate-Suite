#!/usr/bin/env bash
mkdir -p ./rec_notfall
# Scannt zivile Flugnotfrequenz (121.5 MHz AM), 2m Anruf (145.5 MHz FM) und 70cm Anruf (433.5 MHz FM)
rtl_fm -d 00000100 -M am -f 121.500M -s 16k -l 45 -g 42 | \
  sox -t raw -r 16k -e signed -b 16 -c 1 - "./rec_notfall/guard_121_5_$(date -u +%Y%m%d_%H%M%S).wav" silence 1 0.2 3% 1 2.5 3%
