#ifndef PSP_IMGGEN_H
#define PSP_IMGGEN_H

#include <stddef.h>

/* Generiert ein 240x136 Pixel-Kunstwerk passend zum Prompt, zeigt es kurz an
 * und speichert es als echte 24-Bit BMP-Datei unter ms0:/PICTURE/.
 * Gibt 1 zurueck wenn ein Bildbefehl erkannt wurde, sonst 0. */
int psp_imggen_try_generate(const char *prompt, char *reply_out, size_t max_len);

#endif
