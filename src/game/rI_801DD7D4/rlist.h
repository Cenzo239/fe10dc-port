#ifndef RI_RLIST_H
#define RI_RLIST_H
/* Reference counted UI node and the std::list-style container that holds them.
   The list keeps a size word followed by a sentinel (prev, next). */
#ifdef __cplusplus
extern "C" {
#endif
void fn_80079210(void*);
void* fn_80079150(int);
extern char lbl_80389464[];
extern char __files[];
int fn_80290B48(void*, const char*, ...);
void fn_80291BD0(void);
#ifdef __cplusplus
}
#endif

#if TARGET_PC
class RObj {
public:
    uint32_t fe10_vt; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */
    void destroy(int a0) { return fe10_vcall_vt<void>(this, this->fe10_vt, 0x08, a0); }
    int contains(RObj* a0, int a1) { return fe10_vcall_vt<int>(this, this->fe10_vt, 0x0C, a0, a1); }
    RObj* find(int a0, int a1) { return fe10_vcall_vt<RObj*>(this, this->fe10_vt, 0x10, a0, a1); }
    int rc;
};
#else
class RObj {
public:
    virtual void destroy(int);
    virtual int contains(RObj*, int);
    virtual RObj* find(int, int);
    int rc;
};
#endif
#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
typedef struct LNode {
    FE10_P32(struct LNode) prev;
    FE10_P32(struct LNode) next;
    FE10_P32(RObj) val;
} LNode;
#else
typedef struct LNode {
    struct LNode* prev;
    struct LNode* next;
    RObj* val;
} LNode;
#endif
#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
typedef struct RList {
    int size;
    FE10_P32(LNode) prev;
    FE10_P32(LNode) next;
} RList;
#else
typedef struct RList {
    int size;
    LNode* prev;
    LNode* next;
} RList;
#endif
#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */
typedef struct NodeHolder {
    FE10_P32(RList) list;
    FE10_P32(LNode) node;
} NodeHolder;
#else
typedef struct NodeHolder {
    RList* list;
    LNode* node;
} NodeHolder;
#endif

static inline void rRelease(RObj* o) {
    if (o != NULL) {
        if (--o->rc == 0) {
            if (o != NULL) {
                o->destroy(1);
            }
        }
    }
}

static inline void listPopBack(RList* l) {
    LNode* n = l->prev;
    n->prev->next = n->next;
    n->next->prev = n->prev;
    fn_80079210(n);
    l->size--;
}

static inline void listClear(RList* l) {
    while (l->size != 0) {
        rRelease(l->prev->val);
        listPopBack(l);
    }
}

static inline void listFreeAll(RList* l) {
    if (l != NULL) {
        if (l != NULL) {
            if (l != NULL) {
                LNode* p = l->next;
                LNode* e = (LNode*)&l->prev;
                if (p != e) {
                    LNode* last = e->prev;
                    p->prev->next = last->next;
                    last->next->prev = p->prev;
                    while (p != e) {
                        LNode* t = p;
                        p = p->next;
                        fn_80079210(t);
                        l->size--;
                    }
                }
            }
        }
    }
}

static inline LNode* listFind(RList* l, RObj* c) {
    LNode* n = l->next;
    LNode* e = (LNode*)&l->prev;
    while (n != e && n->val != c) {
        n = n->next;
    }
    return n;
}

class NodeGuard {
public:
    RList* list;
    LNode* node;
    NodeGuard(RList* l, LNode* n) {
        list = l;
        node = n;
    }
    ~NodeGuard() {
        if (node != NULL) {
            fn_80079210(node);
        }
    }
};

static inline LNode* nodeAlloc(void) {
    LNode* n = (LNode*)fn_80079150(0xc);
    if (n == NULL) {
        fn_80290B48(__files + 0xa0, lbl_80389464);
        fn_80291BD0();
    }
    return n;
}

static inline void listInsertN(RList* l, LNode* e, LNode* n, RObj* c) {
    NodeGuard h((RList*)&l->prev, n);
#if TARGET_PC
    ptr32<RObj>* vp = &n->val;   /* LNode: 32-bit slots */
#else
    RObj** vp = &n->val;
#endif
    if (vp != NULL) {
        *vp = c;
    }
    h.node = NULL;
    e->prev->next = n;
    n->prev = e->prev;
    e->prev = n;
    n->next = e;
    l->size++;
}

static inline void listInsert(RList* l, LNode* e, RObj* c) {
    LNode* n = nodeAlloc();
    listInsertN(l, e, n, c);
}
static inline void listPushBack(RList* l, RObj* c) {
    listInsert(l, (LNode*)&l->prev, c);
}
#endif
