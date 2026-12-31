#!/usr/bin/env bash
FREE_PCT=$(df / | awk 'NR==2 {gsub("%",""); print 100-$5}')
if [ "$FREE_PCT" -lt 5 ]; then
    find ./rec_notfall -type f -name "*.wav" -printf '%T+ %p\n' | sort | head -n 20 | awk '{print $2}' | xargs -r rm -f
fi
if ! pgrep -x "readsb" >/dev/null && ! pgrep -x "dump1090" >/dev/null; then
    echo "ADS-B Decoder inaktiv -> Starte Selbstheilung..."
    systemctl restart readsb 2>/dev/null || true
fi
