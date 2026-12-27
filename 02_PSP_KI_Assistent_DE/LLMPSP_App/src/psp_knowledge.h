#ifndef PSP_KNOWLEDGE_H
#define PSP_KNOWLEDGE_H

#include <stddef.h>

/* Direkter Fakten-Treffer (Score >= 6) fuer 0.001s Sofort-Antwort */
int psp_knowledge_lookup(const char *query, char *fact_out, size_t max_len);

/* Liefert kompakten Fakten-Spickzettel (Score >= 3) fuer freie 90M-LLM-Prompts */
int psp_knowledge_get_context(const char *query, char *ctx_out, size_t max_len);

#endif
