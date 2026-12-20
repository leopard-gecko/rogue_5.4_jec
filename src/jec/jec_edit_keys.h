#ifndef JEC_EDIT_KEYS_H
#define JEC_EDIT_KEYS_H
/* Editor-only records: F5..FA are not valid UTF-8 bytes in any
 * position. Keep these distinct from Escape, BS, DEL and game keys.
 * Never pass these to the ordinary gameplay input path. */
enum {
    JEC_EDIT_LEFT = 0xf5,
    JEC_EDIT_RIGHT = 0xf6,
    JEC_EDIT_DELETE = 0xf7,
    JEC_EDIT_PREVIOUS = 0xf8,
    JEC_EDIT_INIT_FRUIT_JA = 0xf9,
    JEC_EDIT_INIT_FRUIT_EN = 0xfa
};
#endif
