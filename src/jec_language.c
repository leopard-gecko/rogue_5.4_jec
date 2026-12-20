/* Startup language selection, based on 5.4.5 JEC (LICENSE.TXT). */
#include <stdlib.h>
#include <locale.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>

#include "jec_language.h"
#ifdef _WIN32
extern int jec_win_japanese(void);
#endif

int Jec_ja, Jec_utf8;

static int
system_japanese(void)
{
#ifdef _WIN32
    return jec_win_japanese();
#else
    const char *s = getenv("LC_ALL");
    if (!s || !*s) s = getenv("LC_MESSAGES");
    if (!s || !*s) s = getenv("LANG");
    return s && !strncasecmp(s, "ja", 2) &&
        (!s[2] || strchr("_-.@", s[2]) != NULL);
#endif
}

static int
utf8_locale(const char *locale)
{
    wchar_t c;
    mbstate_t state;
    memset(&state, 0, sizeof state);
    return setlocale(LC_CTYPE, locale) &&
        mbrtowc(&c, "\xe9\x9a\x8e", 3, &state) == 3 && c == 0x968e;
}

void
jec_init_language(const char *options)
{
    const char *s, *end, *value;
    size_t len;
    int automatic = system_japanese();
#ifdef JEC_ORIGINAL_DEFAULTS
    Jec_ja = 0;
#else
    Jec_ja = automatic;
#endif
    for (s = options; s && *s; s = *end ? end + 1 : end) {
        end = s + strcspn(s, ",");
        while (s < end && (*s == ' ' || *s == '\t')) ++s;
        if (end - s < 9 || strncasecmp(s, "language=", 9)) continue;
        value = s + 9;
        len = end - value;
        while (len && (value[len-1] == ' ' || value[len-1] == '\t')) --len;
        if (len == 2 && !strncasecmp(value, "ja", 2)) Jec_ja = 1;
        if (len == 2 && !strncasecmp(value, "en", 2)) Jec_ja = 0;
        if (len == 4 && !strncasecmp(value, "auto", 4)) Jec_ja = automatic;
    }
#if defined(NCURSES_WIDECHAR) && !NCURSES_WIDECHAR
    Jec_ja = 0;
    return;
#endif
    /* English menus also need a UTF-8 locale for names and live switching. */
    Jec_utf8 = 1;
    if (
#ifdef _WIN32
        !utf8_locale(".UTF-8") &&
#endif
        !utf8_locale("") && !utf8_locale("C.UTF-8") &&
        !utf8_locale("UTF-8") && !utf8_locale("en_US.UTF-8") &&
        !utf8_locale("ja_JP.UTF-8")) {
        setlocale(LC_CTYPE, "C");
        Jec_utf8 = 0;
        Jec_ja = 0;
    }
}

/* Keep missile and beam identifiers unchanged for damage and rendering. */
char *
jec_weapon(char *name)
{
    static const struct { char *en, *ja; } names[] = {
        {"mace", "つちほこ"}, {"long sword", "長い剣"}, {"short bow", "短弓"},
        {"arrow", "矢"}, {"dagger", "短剣"}, {"two handed sword", "両手持ちの剣"},
        {"dart", "投げ矢"}, {"shuriken", "手裏剣"}, {"spear", "やり"},
        {"flame", "炎"}, {"ice", "冷気"}, {"bolt", "いなずま"}
    };
    size_t i;
    if (Jec_ja && name)
        for (i = 0; i < sizeof names / sizeof names[0]; ++i)
            if (!strcmp(name, names[i].en)) return names[i].ja;
    return name;
}
