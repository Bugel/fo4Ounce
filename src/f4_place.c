// Placing in red in a settlement, as the PC mod "Place in Red" allows it (own code; the mod's source was only read for which checks it skips). fix/1401ef4e0 (while an item is held), 140208cc0 (when
// it is put down), 1401fbf00 (wires) and 1401f49d0 (things that may otherwise only be scrapped) ask this. Off: the game's own rules. fo4_options.txt: place_in_red = on | off
#include <string.h>
const char *f4_option(const char *name, const char *def);
int f4_place_in_red;
__attribute__((constructor)) static void f4_place_begin(void) { f4_place_in_red = strcmp(f4_option("place_in_red", "on"), "off") != 0; }
