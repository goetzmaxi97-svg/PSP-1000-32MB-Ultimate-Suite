# DratiniFS exFAT & ExtremeSpeed Treiber (PSP-1000 / 32 MB RAM Build)

Kompiliert mit `-Os` (`39 KB` komprimiert) für die **Sony PSP-1000 / 1001** auf Basis von [qberty1337/DratiniFS](https://github.com).

* **Funktion:** Ersetzt `flash0:/kd/fatms.prx` (`sceMSFAT_Driver`) und ermöglicht **exFAT**, **ExtremeSpeed-Partitionen** und **SD-Karten bis 2 TB** ohne 4-GB-Dateilimit.
* **Hinweis für PSP-1000 (`32 MB`):** Für normale `16 GB`–`128 GB` `FAT32`-Karten bleibt der Standard-Treiber aktiv (100 % kompatibel). Bei Einsatz einer `exFAT`-Karte (`256 GB`–`2 TB`) kann `fatms.prx` über den ARK-5 Flash-Browser nach `flash0:/kd/fatms.prx` kopiert werden (vorher Backup anlegen!).
