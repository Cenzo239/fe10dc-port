/* Forward the child-process flag update when a child exists. */
#if TARGET_PC
struct O { unsigned char pad[0x48]; FE10_P32(void) child; };
#else
struct O { unsigned char pad[0x48]; void* child; };
#endif
extern "C" {
void fn_8017AB5C(void*, int);
void fn_800656A4(O* o) { if (o->child) fn_8017AB5C(o->child, 1); }
}
