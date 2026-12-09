static unsigned int random_next = 1;

/* FE10 port: called from asm-fallback game functions (opwords, no relocation); keep it in the dead-stripped link */
#pragma push
#pragma force_active on
int rand() {
    random_next = random_next * 1103515245 + 12345;
    return ((random_next >> 16) & 0x7fff);
}
#pragma pop

void srand(unsigned int seed) {
    random_next = seed;
}
