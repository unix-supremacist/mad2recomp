/* page 08040000: x86->C (xrc). Generated; do not edit. */
#define XRC_PAGE 1
#include "xrc.h"

/* ---- 08049000 ---- */
void XRC_CC xf_08049010(XCtx *c);
void XRC_CC xf_08049000(XCtx *c);
XRC_THUNK(08049000)
void XRC_CC xf_08049000(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x8049000u)
    /* 08049000 and and esp, -0x10 */
    { u32 _a = (r_esp), _b = (0xfffffff0u), _r = (_a & _b);
      r_esp = (_r);
    }
    /* 08049003 call call +0x8 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049008u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x8049010u, xf_08049010, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x8049008u; }
    /* 08049008 hlt hlt */
    XRC_UD(0x8049008u); /* privileged: #GP in user mode */
}

/* ---- 08049010 ---- */
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_08049390(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_08049520(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_080493e0(XCtx *c);
void XRC_CC xf_08049010(XCtx *c);
XRC_THUNK(08049010)
#define XRC_XIN_ { X[0] = c->x[0]; }
#define XRC_XOUT_ { c->x[0] = X[0]; }
#define XRC_XN_ 0x01u
#define XRC_IXOUT_ XRC_XOUT_
#define XRC_IXIN_ XRC_XIN_
void XRC_CC xf_08049010(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    u32 ic_a = 0, ic_b = 0, ic_r = 0, icf = 0; u8 ic_op = 0, ic_sz = 4;
    XRC_XDECL
    double f0 = 0;
    u32 x_fsw = 0, x_fcw = 0x27f;
    XRC_LOCALS
    XRC_FCW_INIT
    XRC_PROLOGUE
    XRC_FN_ENTER(0x8049010u)
    XRC_XENTRY
    /* 08049010 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 08049011 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 08049012 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 08049013 sub sub esp, 0x60 */
    r_esp -= 0x60u;
    /* 08049016 mov mov ecx, -1 */
    r_ecx = (0xffffffffu);
    /* 0804901b mov mov edx, -1 */
    r_edx = (0xffffffffu);
    /* 08049020 call call +0x36b */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049025u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 08049025 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049027 lea lea esi, [eax + eax*2] */
    { u32 _ea = (r_eax + r_eax * 2);
    r_esi = (_ea);
    }
    /* 0804902a mov mov edi, -0x6db6db6d */
    r_edi = (0x92492493u);
    /* 0804902f imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049031 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049033 mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049035 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 08049038 sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 0804903b add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804903d lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 08049044 sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 08049046 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049048 xor xor ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 0804904a xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 0804904c call call +0x33f */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049051u;
    { enum { x_sm_ = 0x6f, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 08049051 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049053 add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 08049055 lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 08049058 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 0804905a imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 0804905c add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804905e mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049060 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 08049063 sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 08049066 add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049068 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 0804906f sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 08049071 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049073 inc inc edx */
    { u32 _a = (r_edx), _r = _a + 1; r_edx = (_r); }
    /* 08049074 mov mov ecx, 1 */
    r_ecx = (0x1u);
    /* 08049079 call call +0x312 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x804907eu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 0804907e mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049080 add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 08049082 lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 08049085 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049087 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049089 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804908b mov mov eax, edx */
    r_eax = (r_edx);
    /* 0804908d shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 08049090 sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 08049093 add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049095 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 0804909c sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 0804909e add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490a0 add add edx, 2 */
    { u32 _a = (r_edx), _b = (0x2u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490a3 mov mov ecx, 2 */
    r_ecx = (0x2u);
    /* 080490a8 call call +0x2e3 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80490adu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 080490ad mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 080490af add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 080490b1 lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 080490b4 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080490b6 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 080490b8 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490ba mov mov eax, edx */
    r_eax = (r_edx);
    /* 080490bc shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 080490bf sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 080490c2 add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490c4 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 080490cb sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 080490cd add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490cf add add edx, 3 */
    { u32 _a = (r_edx), _b = (0x3u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490d2 mov mov ecx, 3 */
    r_ecx = (0x3u);
    /* 080490d7 call call +0x2b4 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80490dcu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 080490dc mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 080490de add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 080490e0 lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 080490e3 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080490e5 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 080490e7 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490e9 mov mov eax, edx */
    r_eax = (r_edx);
    /* 080490eb shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 080490ee sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 080490f1 add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490f3 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 080490fa sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 080490fc add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080490fe add add edx, 4 */
    { u32 _a = (r_edx), _b = (0x4u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049101 mov mov ecx, 4 */
    r_ecx = (0x4u);
    /* 08049106 call call +0x285 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x804910bu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 0804910b mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0804910d add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0804910f lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 08049112 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049114 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049116 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049118 mov mov eax, edx */
    r_eax = (r_edx);
    /* 0804911a shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 0804911d sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 08049120 add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049122 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 08049129 sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 0804912b add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804912d add add edx, 5 */
    { u32 _a = (r_edx), _b = (0x5u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049130 mov mov ecx, 5 */
    r_ecx = (0x5u);
    /* 08049135 call call +0x256 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x804913au;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 0804913a mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0804913c add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0804913e lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 08049141 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049143 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049145 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049147 mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049149 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 0804914c sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 0804914f add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049151 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 08049158 sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 0804915a add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804915c add add edx, 6 */
    { u32 _a = (r_edx), _b = (0x6u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804915f mov mov ecx, 6 */
    r_ecx = (0x6u);
    /* 08049164 call call +0x227 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049169u;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 08049169 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0804916b add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0804916d lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 08049170 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049172 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049174 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049176 mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049178 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 0804917b sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 0804917e add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 08049180 lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 08049187 sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 08049189 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804918b add add edx, 7 */
    { u32 _a = (r_edx), _b = (0x7u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 0804918e mov mov ecx, 7 */
    r_ecx = (0x7u);
    /* 08049193 call call +0x1f8 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049198u;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 08049198 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0804919a add add ecx, esi */
    { u32 _a = (r_ecx), _b = (r_esi), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0804919c lea lea esi, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_esi = (_ea);
    }
    /* 0804919f mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080491a1 imul imul edi */
    { s64 _p = XMULS(r_eax, r_edi); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 080491a3 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080491a5 mov mov eax, edx */
    r_eax = (r_edx);
    /* 080491a7 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 080491aa sar sar edx, 2 */
    { u32 _a = (r_edx), _n = (0x2u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_edx = (_r); } }
    /* 080491ad add add edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080491af lea lea eax, [edx*8] */
    { u32 _ea = (r_edx * 8);
    r_eax = (_ea);
    }
    /* 080491b6 sub sub edx, eax */
    { u32 _a = (r_edx), _b = (r_eax), _r = (_a - _b);
      r_edx = (_r);
    }
    /* 080491b8 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080491ba add add edx, 8 */
    { u32 _a = (r_edx), _b = (0x8u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 080491bd mov mov ecx, 8 */
    r_ecx = (0x8u);
    /* 080491c2 call call +0x1c9 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80491c7u;
    { enum { x_sm_ = 0x27, x_fm_ = 0x79 }; XCALLMRDKS(0x8049390u, xd_08049390, 256, 0xffu); }
    r_esp = x_s_ + 0x0u; }
    /* 080491c7 add add esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 080491c9 mov mov eax, esi */
    r_eax = (r_esi);
    /* 080491cb sar sar eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_eax = (_r); } }
    /* 080491ce mov mov.d [esp], eax */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_eax);
    }
    /* 080491d1 mov mov ecx, 0x804a080 */
    r_ecx = (0x804a080u);
    /* 080491d6 mov mov edx, esi */
    r_edx = (r_esi);
    /* 080491d8 call call +0x203 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80491ddu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x7d }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x80491ddu; }
    /* 080491dd mov mov ecx, 0x18 */
    r_ecx = (0x18u);
    /* 080491e2 call call +0x339 */
    /* inlined 08049520 */
    {{ r_esp -= 4; MX32(r_esp) = 0x80491e7u;
    /* 08049520 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 08049521 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 08049522 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 08049523 xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 08049525 cmp cmp ecx, 2 */
    { u32 _a = (r_ecx), _b = (0x2u), _r = (_a - _b);
      ic_a = _a; ic_b = _b; 
      (void)_r;
    }
    /* 08049528 jl jl +0x18 */
    if (((s32)ic_a < (s32)ic_b)) goto L_08049542_80491e2;
    /* 0804952a xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 0804952c nop nop.d [eax] */
    { u32 _ea = (r_eax);
    }
L_08049530_80491e2:
    /* 08049530 mov mov edi, ecx */
    r_edi = (r_ecx);
    /* 08049532 dec dec ecx */
    { u32 _a = (r_ecx), _r = _a - 1; r_ecx = (_r); }
    /* 08049533 call call -0x18 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049538u;
    XCALLMDKS(0x8049520u, xf_08049520, 0, 0x00u);
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x8049538u; }
    /* 08049538 lea lea ecx, [edi - 0x2] */
    { XEA_T _ea = (XEA_T)(r_edi) - 0x2u;
    r_ecx = (_ea);
    }
    /* 0804953b add add esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 0804953d cmp cmp edi, 3 */
    { u32 _a = (r_edi), _b = (0x3u), _r = (_a - _b);
      ic_a = _a; ic_b = _b; 
      (void)_r;
    }
    /* 08049540 ja ja -0x12 */
    if (((u32)ic_a > (u32)ic_b)) goto L_08049530_80491e2;
L_08049542_80491e2:
    /* 08049542 add add esi, ecx */
    { u32 _a = (r_esi), _b = (r_ecx), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 08049544 mov mov eax, esi */
    r_eax = (r_esi);
    /* 08049546 add add esp, 4 */
    r_esp += 0x4u;
    /* 08049549 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0804954a pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0804954b ret ret */
    XRC_INL_RET(0, 0x80491e7u, 0x8049520u, LX_80491e2);
    LX_80491e2: ; }}
    /* 080491e7 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 080491e9 sar sar ecx, 0x1f */
    { u32 _a = (r_ecx), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_ecx = (_r); } }
    /* 080491ec mov mov.d [esp], ecx */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_ecx);
    }
    /* 080491ef mov mov ecx, 0x804a087 */
    r_ecx = (0x804a087u);
    /* 080491f4 mov mov edx, eax */
    r_edx = (r_eax);
    /* 080491f6 call call +0x1e5 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80491fbu;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7c }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x80491fbu; }
    /* 080491fb mov mov eax, 7 */
    r_eax = (0x7u);
    /* 08049200 jmp jmp +0x1b */
    goto L_0804921d;
L_08049210:
    /* 08049210 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049212 call call +0x3b5 */
    /* inlined 080495cc */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049217u;
    /* 080495cc lea lea eax, [ecx + edx] */
    { u32 _ea = (r_ecx + r_edx);
    r_eax = (_ea);
    }
    /* 080495cf ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495ccu, LX_8049212);
    LX_8049212: ; }}
L_08049217:
    /* 08049217 inc inc ebx */
    { u32 _a = (r_ebx), _r = _a + 1; r_ebx = (_r); }
    /* 08049218 cmp cmp ebx, 9 */
    { u32 _a = (r_ebx), _b = (0x9u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0804921b je je +0x3c */
    if (((u32)cc_a == (u32)cc_b)) goto L_08049259;
L_0804921d:
    /* 0804921d movzx movzx ecx, bl */
    r_ecx = ((r_ebx & 0xffu));
    /* 08049220 imul imul ecx, ecx, 0xab */
    { s64 _p = XMULS(r_ecx, 0xabu); cf = (_p != (s64)(s32)_p); cc_r = (u32)_p; r_ecx = ((u32)_p); }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049226 shr shr ecx, 9 */
    { u32 _a = (r_ecx), _n = (0x9u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ecx = (_r); } }
    /* 08049229 lea lea ecx, [ecx + ecx*2] */
    { u32 _ea = (r_ecx + r_ecx * 2);
    r_ecx = (_ea);
    }
    /* 0804922c neg neg ecx */
    { u32 _a = 0, _b = (r_ecx), _r = (u32)(0 - _b); r_ecx = (_r); }
    /* 0804922e movzx movzx ecx, cl */
    r_ecx = ((r_ecx & 0xffu));
    /* 08049231 add add ecx, ebx */
    { u32 _a = (r_ecx), _b = (r_ebx), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 08049233 lea lea edx, [ebx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x2u;
    r_edx = (_ea);
    }
    /* 08049236 test test cl, cl */
    { u32 _a = ((r_ecx & 0xffu)), _b = ((r_ecx & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 08049238 je je -0x2a */
    if (((u8)cc_r == 0)) { XRC_INL_PREEMPT() goto L_08049210; }
    /* 0804923a movzx movzx ecx, cl */
    r_ecx = ((r_ecx & 0xffu));
    /* 0804923d cmp cmp ecx, 1 */
    { u32 _a = (r_ecx), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 08049240 jne jne +0xe */
    if (((u32)cc_a != (u32)cc_b)) goto L_08049250;
    /* 08049242 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049244 call call +0x387 */
    /* inlined 080495d0 */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049249u;
    /* 080495d0 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495d2 imul imul eax, edx */
    { s64 _p = XMULS(r_eax, r_edx); icf = (_p != (s64)(s32)_p); ic_r = (u32)_p; r_eax = ((u32)_p); }
    ic_op = CC_MUL; ic_sz = 4; ic_a = icf; ic_b = 0;
    /* 080495d5 ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495d0u, LX_8049244);
    LX_8049244: ; }}
    /* 08049249 jmp jmp -0x34 */
    XRC_INL_PREEMPT() goto L_08049217;
L_08049250:
    /* 08049250 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 08049252 call call +0x381 */
    /* inlined 080495d8 */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049257u;
    /* 080495d8 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495da sub sub eax, edx */
    { u32 _a = (r_eax), _b = (r_edx), _r = (_a - _b);
      r_eax = (_r);
    }
    /* 080495dc ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495d8u, LX_8049252);
    LX_8049252: ; }}
    /* 08049257 jmp jmp -0x42 */
    XRC_INL_PREEMPT() goto L_08049217;
L_08049259:
    /* 08049259 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0804925b sar sar ecx, 0x1f */
    { u32 _a = (r_ecx), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_ecx = (_r); } }
    /* 0804925e mov mov.d [esp], ecx */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_ecx);
    }
    /* 08049261 mov mov ecx, 0x804a08f */
    r_ecx = (0x804a08fu);
    /* 08049266 mov mov edx, eax */
    r_edx = (r_eax);
    /* 08049268 call call +0x173 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x804926du;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7d }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x804926du; }
    /* 0804926d lea lea ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (_ea);
    }
    /* 08049271 call call +0x2da */
    /* inlined 08049550 */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049276u;
    X128 XI[8]; XRC_IXOUT_ XI[0] = c->x[0];
    /* 08049550 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049552 movaps movaps.x xmm0, [0x804a040] */
    { u32 _ea = (0x804a040u);
    XLD(XI[0], _ea);
    }
    /* 08049559 movups movups.x [ecx], xmm0 */
    { u32 _ea = (r_ecx);
    XST(_ea, XI[0]);
    }
    /* 0804955c movaps movaps.x xmm0, [0x804a050] */
    { u32 _ea = (0x804a050u);
    XLD(XI[0], _ea);
    }
    /* 08049563 movups movups.x [ecx + 0x10], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x10u;
    XSTX(_ea, XI[0]);
    }
    /* 08049567 movaps movaps.x xmm0, [0x804a060] */
    { u32 _ea = (0x804a060u);
    XLD(XI[0], _ea);
    }
    /* 0804956e movups movups.x [ecx + 0x20], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x20u;
    XSTX(_ea, XI[0]);
    }
    /* 08049572 movaps movaps.x xmm0, [0x804a070] */
    { u32 _ea = (0x804a070u);
    XLD(XI[0], _ea);
    }
    /* 08049579 movups movups.x [ecx + 0x30], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x30u;
    XSTX(_ea, XI[0]);
    }
    /* 0804957d ret ret */
    { c->x[0] = XI[0]; XRC_IXIN_ XRC_INL_RET(0, 0x0u, 0x8049550u, LX_8049271) }
    LX_8049271: ; }}
    /* 08049276 mov mov.d edx, [esp + 0x5c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x5cu;
    r_edx = (MX32(_ea));
    }
    /* 0804927a add add.d edx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    { u32 _a = (r_edx), _b = (MX32(_ea)), _r = (_a + _b);
      r_edx = (_r);
    }
    }
    /* 0804927e mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049280 sar sar eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_eax = (_r); } }
    /* 08049283 mov mov.d [esp], eax */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_eax);
    }
    /* 08049286 mov mov ecx, 0x804a0a1 */
    r_ecx = (0x804a0a1u);
    /* 0804928b call call +0x150 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049290u;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x78 }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x8049290u; }
    /* 08049290 mov mov.d [esp], 0 */
    { u32 _ea = (r_esp);
    M32(_ea) = (0x0u);
    }
    /* 08049297 mov mov ecx, 0x804a0ad */
    r_ecx = (0x804a0adu);
    /* 0804929c mov mov edx, 0x4cb2 */
    r_edx = (0x4cb2u);
    /* 080492a1 call call +0x13a */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80492a6u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x7f }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x80492a6u; }
    /* 080492a6 call call +0x2d5 */
    /* inlined 08049580 */
    {{ r_esp -= 4; MX32(r_esp) = 0x80492abu;
    X128 XI[8]; XRC_IXOUT_ XI[0] = c->x[0];
    /* 08049580 movsd movsd.q xmm0, [0x804a008] */
    { u32 _ea = (0x804a008u);
    XI[0].q[0] = M64(_ea); XI[0].q[1] = 0;
    }
    /* 08049588 ret ret */
    { c->x[0] = XI[0]; XRC_IXIN_ XRC_INL_RET(0, 0x0u, 0x8049580u, LX_80492a6) }
    LX_80492a6: ; }}
    /* 080492ab mulsd mulsd.q xmm0, [0x804a000] */
    { u32 _ea = (0x804a000u);
    { X128 _d = X[0], _r = X[0]; X128 _s; _s.q[0] = M64(_ea); _s.q[1] = 0; _r.d[0] = _d.d[0] * _s.d[0]; X[0] = _r; } 
    }
    /* 080492b3 movsd movsd.q [esp + 0x8], xmm0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    MX64(_ea) = X[0].q[0];
    }
    /* 080492b9 fld fld.q [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    f0 = MXF64(_ea);
    }
    /* 080492bd fnstcw fnstcw.w [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    MX16(_ea) = (u16)x_fcw;
    }
    /* 080492c1 movzx movzx.w eax, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_eax = (MX16(_ea));
    }
    /* 080492c6 or or eax, 0xc00 */
    { u32 _a = (r_eax), _b = (0xc00u), _r = (_a | _b);
      r_eax = (_r);
    }
    /* 080492cb mov mov.w [esp + 0x6], ax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x6u;
    MX16(_ea) = ((r_eax & 0xffffu));
    }
    /* 080492d0 fldcw fldcw.w [esp + 0x6] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x6u;
    XRC_FLDCW(MX16(_ea))
    }
    /* 080492d4 fistp fistp.q [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    MX64(_ea) = xrc_i64(xrc_rint(f0, x_fcw >> 10));
    }
    /* 080492d8 fldcw fldcw.w [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    XRC_FLDCW(MX16(_ea))
    }
    /* 080492dc mov mov.d edx, [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    r_edx = (MX32(_ea));
    }
    /* 080492e0 mov mov.d eax, [esp + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 080492e4 mov mov.d [esp], eax */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_eax);
    }
    /* 080492e7 mov mov ecx, 0x804a0bb */
    r_ecx = (0x804a0bbu);
    /* 080492ec call call +0xef */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x80492f1u;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x70 }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x80492f1u; }
    /* 080492f1 mov mov.d [esp], 0x2e53ac0d */
    { u32 _ea = (r_esp);
    M32(_ea) = (0x2e53ac0du);
    }
    /* 080492f8 mov mov ecx, 0x804a0cb */
    r_ecx = (0x804a0cbu);
    /* 080492fd mov mov edx, 0x1215f2b3 */
    r_edx = (0x1215f2b3u);
    /* 08049302 call call +0xd9 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049307u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x76 }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x8049307u; }
    /* 08049307 movups movups.x xmm0, [0x804a030] */
    { u32 _ea = (0x804a030u);
    XLD(X[0], _ea);
    }
    /* 0804930e movaps movaps.x [esp + 0x10], xmm0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    XSTX(_ea, X[0]);
    }
    /* 08049313 lea lea ebx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ebx = (_ea);
    }
    /* 08049317 mov mov eax, 0xf3 */
    r_eax = (0xf3u);
    /* 0804931c xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 0804931e xor xor edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a ^ _b);
      r_edx = (_r);
    }
    /* 08049320 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049322u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049322 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 08049324 jne jne +0x54 */
    if (((u32)cc_r != 0)) goto L_0804937a;
    /* 08049326 mov mov.d eax, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 0804932a lea lea eax, [eax*8 + 0x3] */
    { XEA_T _ea = (XEA_T)((u32)(r_eax * 8)) + 0x3u;
    r_eax = (_ea);
    }
    /* 08049331 mov mov gs, ax */
    xrc_set_seg(c, 5, ((r_eax & 0xffffu)) & 0xffffu);
    /* 08049333 call call +0x258 */
    /* inlined 08049590 */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049338u;
    /* 08049590 mov mov eax, 0x4d2 */
    r_eax = (0x4d2u);
    /* 08049595 mov mov.d [0x4], eax */
    { u32 _ea = (XRC_SEG_GS + (0x4u));
    M32(_ea) = (r_eax);
    }
    /* 0804959b ret ret */
    XRC_INL_RET(0, 0x0u, 0x8049590u, LX_8049333);
    LX_8049333: ; }}
    /* 08049338 call call +0x263 */
    /* inlined 080495a0 */
    {{ r_esp -= 4; MX32(r_esp) = 0x804933du;
    /* 080495a0 mov mov eax, 8 */
    r_eax = (0x8u);
    /* 080495a5 mov mov edx, 0x10e1 */
    r_edx = (0x10e1u);
    /* 080495aa mov mov.d [eax], edx */
    { u32 _ea = (XRC_SEG_GS + (r_eax));
    M32(_ea) = (r_edx);
    }
    /* 080495ad ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495a0u, LX_8049338);
    LX_8049338: ; }}
    /* 0804933d call call +0x26e */
    /* inlined 080495b0 */
    {{ r_esp -= 4; MX32(r_esp) = 0x8049342u;
    /* 080495b0 mov mov.d eax, [0x4] */
    { u32 _ea = (XRC_SEG_GS + (0x4u));
    r_eax = (M32(_ea));
    }
    /* 080495b6 ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495b0u, LX_804933d);
    LX_804933d: ; }}
    /* 08049342 mov mov edi, eax */
    r_edi = (r_eax);
    /* 08049344 add add.d edi, [0x804b0ec] */
    { u32 _ea = (0x804b0ecu);
    { u32 _a = (r_edi), _b = (M32(_ea)), _r = (_a + _b);
      r_edi = (_r);
    }
    }
    /* 0804934a call call +0x271 */
    /* inlined 080495c0 */
    {{ r_esp -= 4; MX32(r_esp) = 0x804934fu;
    /* 080495c0 mov mov.d ecx, [0x8] */
    { u32 _ea = (XRC_SEG_GS + (0x8u));
    r_ecx = (M32(_ea));
    }
    /* 080495c7 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495c9 ret ret */
    XRC_INL_RET(0, 0x0u, 0x80495c0u, LX_804934a);
    LX_804934a: ; }}
    /* 0804934f imul imul esi, eax, 0x2710 */
    { s64 _p = XMULS(r_eax, 0x2710u); cf = (_p != (s64)(s32)_p); cc_r = (u32)_p; r_esi = ((u32)_p); }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 08049355 mov mov eax, 0x5f5e100 */
    r_eax = (0x5f5e100u);
    /* 0804935a imul imul.d [0x804b0f0] */
    { u32 _ea = (0x804b0f0u);
    { s64 _p = XMULS(r_eax, M32(_ea)); r_eax = (u32)_p; r_edx = (u32)((u64)_p >> 32); cf = (_p != (s64)(s32)_p); cc_r = r_eax; }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    }
    /* 08049360 add add esi, edi */
    { u32 _a = (r_esi), _b = (r_edi), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 08049362 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 08049364 sar sar ecx, 0x1f */
    { u32 _a = (r_ecx), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_ecx = (_r); } }
    /* 08049367 add add esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_esi = (_r);
    }
    /* 08049369 adc adc edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b + cf);
      r_edx = (_r);
    }
    /* 0804936b mov mov.d [esp], edx */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_edx);
    }
    /* 0804936e mov mov ecx, 0x804a0d7 */
    r_ecx = (0x804a0d7u);
    /* 08049373 mov mov edx, esi */
    r_edx = (r_esi);
    /* 08049375 call call +0x66 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x804937au;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7e }; XCALLMDKS(0x80493e0u, xf_080493e0, 0, 0x00u); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x804937au; }
L_0804937a:
    /* 0804937a mov mov eax, 1 */
    r_eax = (0x1u);
    /* 0804937f xor xor ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 08049381 xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 08049383 xor xor edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a ^ _b);
      r_edx = (_r);
    }
    /* 08049385 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049387u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049387 add add esp, 0x60 */
    r_esp += 0x60u;
    /* 0804938a pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0804938b pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0804938c pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 0804938d ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURNX(0); }
}
#undef XRC_XIN_
#undef XRC_XOUT_
#undef XRC_XN_
#undef XRC_IXIN_
#undef XRC_IXOUT_

/* ---- 08049390 ---- */
void XRC_CC xf_08049390(XCtx *c);
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(08049390)
void XRC_CC xf_08049390(XCtx *c) XRC_DWRAP(08049390, 0x0u)
u32 XRC_CC xd_08049390(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x8049390u)
    /* 08049390 cmp cmp ecx, 7 */
    { u32 _a = (r_ecx), _b = (0x7u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 08049393 ja ja +0x3a */
    if (((u32)cc_a > (u32)cc_b)) goto L_080493cf;
    /* 08049395 mov mov eax, edx */
    r_eax = (r_edx);
    /* 08049397 jmp jmp.d [ecx*4 + 0x804a010] */
    { u32 _ea = (r_ecx * 4 + 0x804a010u);
    switch (_ea) {
    case 0x804a010u: goto L_0804939e;
    case 0x804a014u: goto L_080493b6;
    case 0x804a018u: goto L_080493aa;
    case 0x804a01cu: goto L_080493ae;
    case 0x804a020u: goto L_080493a2;
    case 0x804a024u: goto L_080493be;
    case 0x804a028u: goto L_080493c5;
    case 0x804a02cu: goto L_080493b2;
    }
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN_D(0);
    }
    }
L_0804939e:
    /* 0804939e add add eax, 0xb */
    { u32 _a = (r_eax), _b = (0xbu), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 080493a1 ret ret */
    XRC_RETURN_D(0);
L_080493a2:
    /* 080493a2 lea lea eax, [eax*8 + 0x35] */
    { XEA_T _ea = (XEA_T)((u32)(r_eax * 8)) + 0x35u;
    r_eax = (_ea);
    }
    /* 080493a9 ret ret */
    XRC_RETURN_D(0);
L_080493aa:
    /* 080493aa xor xor eax, 0x25 */
    { u32 _a = (r_eax), _b = (0x25u), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 080493ad ret ret */
    XRC_RETURN_D(0);
L_080493ae:
    /* 080493ae add add eax, -0x29 */
    { u32 _a = (r_eax), _b = (0xffffffd7u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 080493b1 ret ret */
    XRC_RETURN_D(0);
L_080493b2:
    /* 080493b2 or or eax, 0x59 */
    { u32 _a = (r_eax), _b = (0x59u), _r = (_a | _b);
      r_eax = (_r);
    }
    /* 080493b5 ret ret */
    XRC_RETURN_D(0);
L_080493b6:
    /* 080493b6 lea lea ecx, [eax + eax*2] */
    { u32 _ea = (r_eax + r_eax * 2);
    r_ecx = (_ea);
    }
    /* 080493b9 shl shl ecx, 3 */
    { u32 _a = (r_ecx), _n = (0x3u) & 31; if (_n) { u32 _r = (_a << _n);  r_ecx = (_r); } }
    /* 080493bc jmp jmp +0xc */
    goto L_080493ca;
L_080493be:
    /* 080493be imul imul eax, eax */
    { s64 _p = XMULS(r_eax, r_eax); cf = (_p != (s64)(s32)_p); cc_r = (u32)_p; r_eax = ((u32)_p); }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 080493c1 add add eax, 0x43 */
    { u32 _a = (r_eax), _b = (0x43u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 080493c4 ret ret */
    XRC_RETURN_D(0);
L_080493c5:
    /* 080493c5 mov mov ecx, 0x47 */
    r_ecx = (0x47u);
L_080493ca:
    /* 080493ca sub sub ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      r_ecx = (_r);
    }
    /* 080493cc mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080493ce ret ret */
    XRC_RETURN_D(0);
L_080493cf:
    /* 080493cf mov mov eax, -1 */
    r_eax = (0xffffffffu);
    /* 080493d4 ret ret */
    XRC_RETURN_D(0);
}

/* ---- 080493e0 ---- */
void XRC_CC xf_080493e0(XCtx *c);
XRC_THUNK(080493e0)
void XRC_CC xf_080493e0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x80493e0u)
    /* 080493e0 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 080493e1 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 080493e2 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 080493e3 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 080493e4 sub sub esp, 0x18 */
    r_esp -= 0x18u;
    /* 080493e7 mov mov edi, edx */
    r_edi = (r_edx);
    /* 080493e9 mov mov.d esi, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_esi = (MX32(_ea));
    }
    /* 080493ed mov mov edx, -1 */
    r_edx = (0xffffffffu);
    /* 080493f2 nop nop.w [eax + eax] */
    { u32 _ea = (r_eax + r_eax);
    }
L_08049400:
    /* 08049400 cmp cmp.b [ecx + edx + 0x1], 0 */
    { XEA_T _ea = (XEA_T)((u32)(r_ecx + r_edx)) + 0x1u;
    { u32 _a = (MX8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 08049405 lea lea edx, [edx + 0x1] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x1u;
    r_edx = (_ea);
    }
    /* 08049408 jne jne -0xa */
    if (((u8)cc_a != (u8)cc_b)) goto L_08049400;
    /* 0804940a mov mov eax, 4 */
    r_eax = (0x4u);
    /* 0804940f mov mov ebx, 1 */
    r_ebx = (0x1u);
    /* 08049414 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049416u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049416 mov mov eax, 4 */
    r_eax = (0x4u);
    /* 0804941b mov mov ecx, 0x804a0df */
    r_ecx = (0x804a0dfu);
    /* 08049420 mov mov edx, 3 */
    r_edx = (0x3u);
    /* 08049425 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049427u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049427 mov mov eax, esi */
    r_eax = (r_esi);
    /* 08049429 sar sar eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_eax = (_r); } }
    /* 0804942c mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 0804942e xor xor ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 08049430 mov mov ebx, edi */
    r_ebx = (r_edi);
    /* 08049432 xor xor ebx, eax */
    { u32 _a = (r_ebx), _b = (r_eax), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 08049434 sub sub ebx, eax */
    { u32 _a = (r_ebx), _b = (r_eax), _r = (_a - _b);
      cf = xcf_sub(4, _a, _b);
      r_ebx = (_r);
    }
    /* 08049436 sbb sbb ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b - cf);
      cc_op = CC_SUB; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_sbb(4, _a, _b, cf);
      r_ecx = (_r);
    }
    /* 08049438 mov mov.b [esp + 0x17], 0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x17u;
    MX8(_ea) = (0x0u);
    }
    /* 0804943d mov mov esi, 0x16 */
    r_esi = (0x16u);
    /* 08049442 nop nop.w [eax + eax] */
    { u32 _ea = (r_eax + r_eax);
    }
L_08049450:
    /* 08049450 mov mov edx, ebx */
    r_edx = (r_ebx);
    /* 08049452 shrd shrd edx, ecx, 1 */
    { u32 _a = (r_edx), _b = (r_ecx), _n = (0x1u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_edx = (_r); } }
    /* 08049456 mov mov edi, ecx */
    r_edi = (r_ecx);
    /* 08049458 shr shr edi, 1 */
    { u32 _a = (r_edi), _n = (0x1u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n); cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; cf = (_a >> (_n - 1)) & 1; r_edi = (_r); } }
    /* 0804945a mov mov eax, ebx */
    r_eax = (r_ebx);
    /* 0804945c shrd shrd ebx, ecx, 2 */
    { u32 _a = (r_ebx), _b = (r_ecx), _n = (0x2u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_ebx = (_r); } }
    /* 08049460 shr shr ecx, 2 */
    { u32 _a = (r_ecx), _n = (0x2u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ecx = (_r); } }
    /* 08049463 add add ebx, edx */
    { u32 _a = (r_ebx), _b = (r_edx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_ebx = (_r);
    }
    /* 08049465 adc adc ecx, edi */
    { u32 _a = (r_ecx), _b = (r_edi), _r = (_a + _b + cf);
      cc_op = CC_ADD; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_adc(4, _a, _b, cf);
      r_ecx = (_r);
    }
    /* 08049467 mov mov edx, ebx */
    r_edx = (r_ebx);
    /* 08049469 shrd shrd edx, ecx, 4 */
    { u32 _a = (r_edx), _b = (r_ecx), _n = (0x4u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_edx = (_r); } }
    /* 0804946d mov mov edi, ecx */
    r_edi = (r_ecx);
    /* 0804946f shr shr edi, 4 */
    { u32 _a = (r_edi), _n = (0x4u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_edi = (_r); } }
    /* 08049472 add add edx, ebx */
    { u32 _a = (r_edx), _b = (r_ebx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_edx = (_r);
    }
    /* 08049474 adc adc edi, ecx */
    { u32 _a = (r_edi), _b = (r_ecx), _r = (_a + _b + cf);
      cc_op = CC_ADD; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_adc(4, _a, _b, cf);
      r_edi = (_r);
    }
    /* 08049476 mov mov ebx, edx */
    r_ebx = (r_edx);
    /* 08049478 shrd shrd ebx, edi, 8 */
    { u32 _a = (r_ebx), _b = (r_edi), _n = (0x8u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_ebx = (_r); } }
    /* 0804947c mov mov ebp, edi */
    r_ebp = (r_edi);
    /* 0804947e shr shr ebp, 8 */
    { u32 _a = (r_ebp), _n = (0x8u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ebp = (_r); } }
    /* 08049481 add add ebx, edx */
    { u32 _a = (r_ebx), _b = (r_edx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_ebx = (_r);
    }
    /* 08049483 adc adc ebp, edi */
    { u32 _a = (r_ebp), _b = (r_edi), _r = (_a + _b + cf);
      cc_op = CC_ADD; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_adc(4, _a, _b, cf);
      r_ebp = (_r);
    }
    /* 08049485 mov mov edx, ebx */
    r_edx = (r_ebx);
    /* 08049487 shrd shrd edx, ebp, 0x10 */
    { u32 _a = (r_edx), _b = (r_ebp), _n = (0x10u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_edx = (_r); } }
    /* 0804948b mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 0804948d shr shr ecx, 0x10 */
    { u32 _a = (r_ecx), _n = (0x10u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ecx = (_r); } }
    /* 08049490 add add edx, ebx */
    { u32 _a = (r_edx), _b = (r_ebx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_edx = (_r);
    }
    /* 08049492 adc adc ecx, ebp */
    { u32 _a = (r_ecx), _b = (r_ebp), _r = (_a + _b + cf);
      r_ecx = (_r);
    }
    /* 08049494 add add edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_edx = (_r);
    }
    /* 08049496 adc adc ecx, 0 */
    { u32 _a = (r_ecx), _b = (0x0u), _r = (_a + _b + cf);
      cc_op = CC_ADD; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_adc(4, _a, _b, cf);
      r_ecx = (_r);
    }
    /* 08049499 mov mov edi, edx */
    r_edi = (r_edx);
    /* 0804949b shrd shrd edi, ecx, 3 */
    { u32 _a = (r_edi), _b = (r_ecx), _n = (0x3u) & 31; if (_n) { u32 _r = (_a >> _n) | (_b << (32 - _n)); cf = (_a >> (_n - 1)) & 1u; cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = 0; cc_r = _r; r_edi = (_r); } }
    /* 0804949f shr shr ecx, 3 */
    { u32 _a = (r_ecx), _n = (0x3u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ecx = (_r); } }
    /* 080494a2 and and edx, -8 */
    { u32 _a = (r_edx), _b = (0xfffffff8u), _r = (_a & _b);
      r_edx = (_r);
    }
    /* 080494a5 lea lea edx, [edx + edi*2] */
    { u32 _ea = (r_edx + r_edi * 2);
    r_edx = (_ea);
    }
    /* 080494a8 sub sub eax, edx */
    { u32 _a = (r_eax), _b = (r_edx), _r = (_a - _b);
      r_eax = (_r);
    }
    /* 080494aa mov mov ebx, eax */
    r_ebx = (r_eax);
    /* 080494ac add add bl, -0xa */
    { u32 _a = ((r_ebx & 0xffu)), _b = (0xfffffff6u), _r = (_a + _b);
      SET8L(r_ebx, _r);
    }
    /* 080494af xor xor edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a ^ _b);
      r_edx = (_r);
    }
    /* 080494b1 cmp cmp eax, 0xa */
    { u32 _a = (r_eax), _b = (0xau), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 080494b4 setae setae dl */
    SET8L(r_edx, (u32)(((u32)cc_a >= (u32)cc_b)));
    /* 080494b7 movzx movzx ebx, bl */
    r_ebx = ((r_ebx & 0xffu));
    /* 080494ba cmovb cmovb ebx, eax */
    if (((u32)cc_a < (u32)cc_b)) { r_ebx = (r_eax); }
    /* 080494bd add add edx, edi */
    { u32 _a = (r_edx), _b = (r_edi), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_edx = (_r);
    }
    /* 080494bf adc adc ecx, 0 */
    { u32 _a = (r_ecx), _b = (0x0u), _r = (_a + _b + cf);
      r_ecx = (_r);
    }
    /* 080494c2 add add bl, 0x30 */
    { u32 _a = ((r_ebx & 0xffu)), _b = (0x30u), _r = (_a + _b);
      SET8L(r_ebx, _r);
    }
    /* 080494c5 mov mov.b [esp + esi], bl */
    { u32 _ea = (r_esp + r_esi);
    M8(_ea) = ((r_ebx & 0xffu));
    }
    /* 080494c8 dec dec esi */
    { u32 _a = (r_esi), _r = _a - 1; r_esi = (_r); }
    /* 080494c9 mov mov ebx, edx */
    r_ebx = (r_edx);
    /* 080494cb or or edx, ecx */
    { u32 _a = (r_edx), _b = (r_ecx), _r = (_a | _b);
      cc_op = CC_LOGIC; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = 0;
      r_edx = (_r);
    }
    /* 080494cd jne jne -0x7f */
    if (((u32)cc_r != 0)) goto L_08049450;
    /* 080494cf cmp cmp.d [esp + 0x2c], 0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_r = _r; 
    }
    }
    /* 080494d4 js js +0x3 */
    if (((s32)cc_r < 0)) goto L_080494d9;
    /* 080494d6 inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
    /* 080494d7 jmp jmp +0x4 */
    goto L_080494dd;
L_080494d9:
    /* 080494d9 mov mov.b [esp + esi], 0x2d */
    { u32 _ea = (r_esp + r_esi);
    M8(_ea) = (0x2du);
    }
L_080494dd:
    /* 080494dd lea lea ecx, [esp + esi] */
    { u32 _ea = (r_esp + r_esi);
    r_ecx = (_ea);
    }
    /* 080494e0 mov mov edx, -1 */
    r_edx = (0xffffffffu);
    /* 080494e5 nop nop.w [eax + eax] */
    { u32 _ea = (r_eax + r_eax);
    }
L_080494f0:
    /* 080494f0 cmp cmp.b [ecx + edx + 0x1], 0 */
    { XEA_T _ea = (XEA_T)((u32)(r_ecx + r_edx)) + 0x1u;
    { u32 _a = (MX8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 080494f5 lea lea edx, [edx + 0x1] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x1u;
    r_edx = (_ea);
    }
    /* 080494f8 jne jne -0xa */
    if (((u8)cc_a != (u8)cc_b)) goto L_080494f0;
    /* 080494fa mov mov eax, 4 */
    r_eax = (0x4u);
    /* 080494ff mov mov ebx, 1 */
    r_ebx = (0x1u);
    /* 08049504 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049506u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049506 mov mov eax, 4 */
    r_eax = (0x4u);
    /* 0804950b mov mov ecx, 0x804a0e3 */
    r_ecx = (0x804a0e3u);
    /* 08049510 mov mov edx, 1 */
    r_edx = (0x1u);
    /* 08049515 int int -0x80 */
    { XRC_SPILL c->eip = 0x8049517u; xrc_int(c, 0x80u); XRC_FILL }
    /* 08049517 add add esp, 0x18 */
    r_esp += 0x18u;
    /* 0804951a pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0804951b pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0804951c pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 0804951d pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 0804951e ret ret */
    XRC_RETURN(0);
}

/* ---- 08049520 ---- */
void XRC_CC xf_08049520(XCtx *c);
XRC_THUNK(08049520)
void XRC_CC xf_08049520(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x8049520u)
    /* 08049520 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 08049521 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 08049522 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 08049523 xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 08049525 cmp cmp ecx, 2 */
    { u32 _a = (r_ecx), _b = (0x2u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 08049528 jl jl +0x18 */
    if (((s32)cc_a < (s32)cc_b)) goto L_08049542;
    /* 0804952a xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 0804952c nop nop.d [eax] */
    { u32 _ea = (r_eax);
    }
L_08049530:
    /* 08049530 mov mov edi, ecx */
    r_edi = (r_ecx);
    /* 08049532 dec dec ecx */
    { u32 _a = (r_ecx), _r = _a - 1; r_ecx = (_r); }
    /* 08049533 call call -0x18 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x8049538u;
    { enum { x_sm_ = 0x62, x_fm_ = 0x61 }; XCALLDK(0x8049520u, xf_08049520, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x8049538u; }
    /* 08049538 lea lea ecx, [edi - 0x2] */
    { XEA_T _ea = (XEA_T)(r_edi) - 0x2u;
    r_ecx = (_ea);
    }
    /* 0804953b add add esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 0804953d cmp cmp edi, 3 */
    { u32 _a = (r_edi), _b = (0x3u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 08049540 ja ja -0x12 */
    if (((u32)cc_a > (u32)cc_b)) goto L_08049530;
L_08049542:
    /* 08049542 add add esi, ecx */
    { u32 _a = (r_esi), _b = (r_ecx), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 08049544 mov mov eax, esi */
    r_eax = (r_esi);
    /* 08049546 add add esp, 4 */
    r_esp += 0x4u;
    /* 08049549 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0804954a pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0804954b ret ret */
    { enum { x_sm_ = 0x63, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 08049550 ---- */
void XRC_CC xf_08049550(XCtx *c);
u32 XRC_CC xd_08049550(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(08049550)
#define XRC_XIN_ { X[0] = c->x[0]; }
#define XRC_XOUT_ { c->x[0] = X[0]; }
#define XRC_XN_ 0x01u
void XRC_CC xf_08049550(XCtx *c) XRC_DWRAP(08049550, 0x0u)
u32 XRC_CC xd_08049550(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_XDECL
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x8049550u)
    XRC_XENTRY
    /* 08049550 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 08049552 movaps movaps.x xmm0, [0x804a040] */
    { u32 _ea = (0x804a040u);
    XLD(X[0], _ea);
    }
    /* 08049559 movups movups.x [ecx], xmm0 */
    { u32 _ea = (r_ecx);
    XST(_ea, X[0]);
    }
    /* 0804955c movaps movaps.x xmm0, [0x804a050] */
    { u32 _ea = (0x804a050u);
    XLD(X[0], _ea);
    }
    /* 08049563 movups movups.x [ecx + 0x10], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x10u;
    XSTX(_ea, X[0]);
    }
    /* 08049567 movaps movaps.x xmm0, [0x804a060] */
    { u32 _ea = (0x804a060u);
    XLD(X[0], _ea);
    }
    /* 0804956e movups movups.x [ecx + 0x20], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x20u;
    XSTX(_ea, X[0]);
    }
    /* 08049572 movaps movaps.x xmm0, [0x804a070] */
    { u32 _ea = (0x804a070u);
    XLD(X[0], _ea);
    }
    /* 08049579 movups movups.x [ecx + 0x30], xmm0 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x30u;
    XSTX(_ea, X[0]);
    }
    /* 0804957d ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURNXD(0); }
}
#undef XRC_XIN_
#undef XRC_XOUT_
#undef XRC_XN_

/* ---- 08049580 ---- */
void XRC_CC xf_08049580(XCtx *c);
u32 XRC_CC xd_08049580(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(08049580)
#define XRC_XIN_ { X[0] = c->x[0]; }
#define XRC_XOUT_ { c->x[0] = X[0]; }
#define XRC_XN_ 0x01u
void XRC_CC xf_08049580(XCtx *c) XRC_DWRAP(08049580, 0x0u)
u32 XRC_CC xd_08049580(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_XDECL
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x8049580u)
    XRC_XENTRY
    /* 08049580 movsd movsd.q xmm0, [0x804a008] */
    { u32 _ea = (0x804a008u);
    X[0].q[0] = M64(_ea); X[0].q[1] = 0;
    }
    /* 08049588 ret ret */
    { enum { x_sm_ = 0x6, x_fm_ = 0x7f }; XRC_RETURNXD(0); }
}
#undef XRC_XIN_
#undef XRC_XOUT_
#undef XRC_XN_

/* ---- 08049590 ---- */
void XRC_CC xf_08049590(XCtx *c);
u32 XRC_CC xd_08049590(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(08049590)
void XRC_CC xf_08049590(XCtx *c) XRC_DWRAP(08049590, 0x0u)
u32 XRC_CC xd_08049590(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x8049590u)
    /* 08049590 mov mov eax, 0x4d2 */
    r_eax = (0x4d2u);
    /* 08049595 mov mov.d [0x4], eax */
    { u32 _ea = (XRC_SEG_GS + (0x4u));
    M32(_ea) = (r_eax);
    }
    /* 0804959b ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495a0 ---- */
void XRC_CC xf_080495a0(XCtx *c);
u32 XRC_CC xd_080495a0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495a0)
void XRC_CC xf_080495a0(XCtx *c) XRC_DWRAP(080495a0, 0x0u)
u32 XRC_CC xd_080495a0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495a0u)
    /* 080495a0 mov mov eax, 8 */
    r_eax = (0x8u);
    /* 080495a5 mov mov edx, 0x10e1 */
    r_edx = (0x10e1u);
    /* 080495aa mov mov.d [eax], edx */
    { u32 _ea = (XRC_SEG_GS + (r_eax));
    M32(_ea) = (r_edx);
    }
    /* 080495ad ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495b0 ---- */
void XRC_CC xf_080495b0(XCtx *c);
u32 XRC_CC xd_080495b0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495b0)
void XRC_CC xf_080495b0(XCtx *c) XRC_DWRAP(080495b0, 0x0u)
u32 XRC_CC xd_080495b0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495b0u)
    /* 080495b0 mov mov.d eax, [0x4] */
    { u32 _ea = (XRC_SEG_GS + (0x4u));
    r_eax = (M32(_ea));
    }
    /* 080495b6 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495c0 ---- */
void XRC_CC xf_080495c0(XCtx *c);
u32 XRC_CC xd_080495c0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495c0)
void XRC_CC xf_080495c0(XCtx *c) XRC_DWRAP(080495c0, 0x0u)
u32 XRC_CC xd_080495c0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495c0u)
    /* 080495c0 mov mov.d ecx, [0x8] */
    { u32 _ea = (XRC_SEG_GS + (0x8u));
    r_ecx = (M32(_ea));
    }
    /* 080495c7 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495c9 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495cc ---- */
void XRC_CC xf_080495cc(XCtx *c);
u32 XRC_CC xd_080495cc(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495cc)
void XRC_CC xf_080495cc(XCtx *c) XRC_DWRAP(080495cc, 0x0u)
u32 XRC_CC xd_080495cc(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495ccu)
    /* 080495cc lea lea eax, [ecx + edx] */
    { u32 _ea = (r_ecx + r_edx);
    r_eax = (_ea);
    }
    /* 080495cf ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495d0 ---- */
void XRC_CC xf_080495d0(XCtx *c);
u32 XRC_CC xd_080495d0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495d0)
void XRC_CC xf_080495d0(XCtx *c) XRC_DWRAP(080495d0, 0x0u)
u32 XRC_CC xd_080495d0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495d0u)
    /* 080495d0 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495d2 imul imul eax, edx */
    { s64 _p = XMULS(r_eax, r_edx); cf = (_p != (s64)(s32)_p); cc_r = (u32)_p; r_eax = ((u32)_p); }
    cc_op = CC_MUL; cc_sz = 4; cc_a = cf; cc_b = 0;
    /* 080495d5 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 080495d8 ---- */
void XRC_CC xf_080495d8(XCtx *c);
u32 XRC_CC xd_080495d8(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(080495d8)
void XRC_CC xf_080495d8(XCtx *c) XRC_DWRAP(080495d8, 0x0u)
u32 XRC_CC xd_080495d8(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x80495d8u)
    /* 080495d8 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 080495da sub sub eax, edx */
    { u32 _a = (r_eax), _b = (r_edx), _r = (_a - _b);
      r_eax = (_r);
    }
    /* 080495dc ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}
