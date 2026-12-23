// Expose the line spacing shared by the default font and the Blood text renderer.
#include "rtext.c"
int brl_text_line_spacing(void) { return textLineSpacing; }
#include "font.c"
