#!/usr/bin/env python3
import math, struct, wave

MORSE = {"A":".-","B":"-...","C":"-.-.","D":"-..","E":".","F":"..-.","G":"--.","H":"....","I":"..","J":".---","K":"-.-","L":".-..","M":"--","N":"-.","O":"---","P":".--.","Q":"--.-","R":".-.","S":"...","T":"-","U":"..-","V":"...-","W":".--","X":"-..-","Y":"-.--","Z":"--..","0":"-----","1":".----","2":"..---","3":"...--","4":"....-","5":".....","6":"-....","7":"--...","8":"---..","9":"----.","/":"-..-."}

def make_cw_wav(text, out_wav="sos_beacon.wav", wpm=18, freq=800, sr=16000):
    dit = 1.2 / wpm
    pcm = bytearray()
    def tone(sec, on):
        n = int(sr * sec)
        for i in range(n):
            val = int(28000 * math.sin(2 * math.pi * freq * i / sr)) if on else 0
            pcm += struct.pack("<h", val)
    for ch in text.upper():
        if ch == " ": tone(dit * 4, False)
        elif ch in MORSE:
            for sym in MORSE[ch]:
                tone(dit * (3 if sym == "-" else 1), True)
                tone(dit, False)
            tone(dit * 2, False)
    with wave.open(out_wav, "wb") as wf:
        wf.setnchannels(1); wf.setsampwidth(2); wf.setframerate(sr); wf.writeframes(bytes(pcm))
