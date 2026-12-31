import glob, json, os, struct

tr_dir = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/Wissensbank_und_Training"
dest_local = "/mnt/c/Users/goetz/Desktop/PSP_MemoryStick_Fertig/PSP/GAME/02_PSP_KI_Assistent_DE/wissen.bin"
dest_repo1 = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/LLMPSP_App/wissen.bin"
dest_repo2 = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/02_PSP_KI_Assistent_DE/wissen.bin"

skip_repo = {"psp_wiki_18k_60_40.jsonl", "psp_funk_wiki_z_v29.jsonl", "psp_ifixit_reparaturen_de.jsonl"}

def norm_umlauts(s):
    return (s.replace("ä", "ae").replace("ö", "oe").replace("ü", "ue")
             .replace("Ä", "Ae").replace("Ö", "Oe").replace("Ü", "Ue").replace("ß", "ss"))

def pack_wdb1(entries):
    offset = 8 + len(entries) * 8
    idx_b, dat_b = bytearray(), bytearray()
    for qb, ab in entries:
        idx_b += struct.pack("<IHH", offset, len(qb), len(ab))
        dat_b += qb + ab
        offset += len(qb) + len(ab)
    return b"WDB1" + struct.pack("<I", len(entries)) + bytes(idx_b) + bytes(dat_b)

seen_all, all_entries = set(), list()
seen_clean, clean_entries = set(), list()

for fp in sorted(glob.glob(os.path.join(tr_dir, "psp_*.jsonl"))):
    bn = os.path.basename(fp)
    if "babylm" in bn or "master" in bn or "100k_healed" in bn or "100k_healed" in bn:
        continue
    is_external = bn in skip_repo
    with open(fp, "r", encoding="utf-8") as f:
        for line in f:
            try:
                msgs = json.loads(line).get("messages", list())
                if len(msgs) >= 2:
                    q = norm_umlauts(msgs[-2]["content"].strip())
                    a = msgs[-1]["content"].strip()
                    if 3 <= len(q) <= 120 and 12 <= len(a) <= 240:
                        ql = q.lower()
                        if ql not in seen_all:
                            seen_all.add(ql)
                            all_entries.append((q.encode("utf-8"), a.encode("utf-8")))
                        if not is_external and ql not in seen_clean:
                            seen_clean.add(ql)
                            clean_entries.append((q.encode("utf-8"), a.encode("utf-8")))
            except Exception:
                pass

os.makedirs(os.path.dirname(dest_local), exist_ok=True)
local_bin = pack_wdb1(all_entries)
with open(dest_local, "wb") as f:
    f.write(local_bin)

clean_bin = pack_wdb1(clean_entries)
for rp in (dest_repo1, dest_repo2):
    with open(rp, "wb") as f:
        f.write(clean_bin)

print(f"Lokale SD-Karte wissen.bin: {len(all_entries)} Eintraege ({len(local_bin)//1024} KB)")
print(f"Saubere GitHub wissen.bin : {len(clean_entries)} Eintraege ({len(clean_bin)//1024} KB)")
