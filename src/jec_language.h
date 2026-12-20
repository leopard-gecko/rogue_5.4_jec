#ifndef JEC_LANGUAGE_H
#define JEC_LANGUAGE_H
#include "unicode_text.h"
char *jec_fruit(void);
char *jec_effect(int type, int which);
char *jec_material(int type, int which);
char *jec_weapon(char *name);
char *jec_monster(int index);
extern int Jec_ja, Jec_utf8;
#define JEC_NAME_BYTES 50
void jec_init_language(const char *options);
#define JSTR(ja,en) (Jec_ja ? (ja) : (en))
/* Private message history, never part of the on-disk format. */
#define JEC_MSG_BYTES 2048
/* Item descriptions are not saved; reserve room for the full UTF-8 label. */
#define JEC_ITEM_BYTES 256
#endif
