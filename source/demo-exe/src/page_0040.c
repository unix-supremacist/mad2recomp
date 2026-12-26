/* page 00400000: x86->C (xrc). Generated; do not edit. */
#define XRC_PAGE 1
#include "xrc.h"

/* ---- 00401030 ---- */
void XRC_CC xf_00401030(XCtx *c);
u32 XRC_CC xd_00401030(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00401030)
void XRC_CC xf_00401030(XCtx *c) XRC_DWRAP(00401030, 0x0u)
u32 XRC_CC xd_00401030(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x401030u)
    /* 00401030 cmp cmp.d [esp + 0x8], 0x10 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    { u32 _a = (MX32(_ea)), _b = (0x10u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401035 je je +0xa */
    if (((u32)cc_a == (u32)cc_b)) goto L_00401041;
    /* 00401037 mov mov.d eax, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 0040103b mov mov.b [eax], 1 */
    { u32 _ea = (r_eax);
    M8(_ea) = (0x1u);
    }
    /* 0040103e xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401040 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
L_00401041:
    /* 00401041 mov mov.d ecx, [0x405038] */
    { u32 _ea = (0x405038u);
    r_ecx = (M32(_ea));
    }
    /* 00401047 mov mov.d edx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edx = (MX32(_ea));
    }
    /* 0040104b mov mov.d [ecx], 1 */
    { u32 _ea = (r_ecx);
    M32(_ea) = (0x1u);
    }
    /* 00401051 mov mov.b [edx], 0 */
    { u32 _ea = (r_edx);
    M8(_ea) = (0x0u);
    }
    /* 00401054 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401056 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00401060 ---- */
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00401060(XCtx *c);
XRC_THUNK(00401060)
void XRC_CC xf_00401060(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x401060u)
    /* 00401060 sub sub esp, 0x58 */
    r_esp -= 0x58u;
    /* 00401063 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 00401068 xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040106a mov mov.d [esp + 0x54], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x54u;
    MX32(_ea) = (r_eax);
    }
    /* 0040106e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040106f push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00401070 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401071 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401072 call call.d [0x40522c] */
    { u32 _ea = (0x40522cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401078u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401078u; }
    }
    /* 00401078 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 0040107a mov mov.d esi, [0x405208] */
    { u32 _ea = (0x405208u);
    r_esi = (M32(_ea));
    }
    /* 00401080 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401081 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401083u;
    { enum { x_sm_ = 0x21, x_fm_ = 0x1 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401083u; }
    /* 00401083 mov mov.d edi, [0x4050c8] */
    { u32 _ea = (0x4050c8u);
    r_edi = (M32(_ea));
    }
    /* 00401089 push push 0x405420 */
    r_esp -= 4; MX32(r_esp) = (0x405420u);
    /* 0040108e mov mov ebx, eax */
    r_ebx = (r_eax);
    /* 00401090 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401092u;
    { enum { x_sm_ = 0x48, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401092u; }
    /* 00401092 push push 0x405450 */
    r_esp -= 4; MX32(r_esp) = (0x405450u);
    /* 00401097 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401099u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401099u; }
    /* 00401099 mov mov.d ecx, [ebx + 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 0040109c mov mov.d edx, [ebx + 0x40] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x40u;
    r_edx = (MX32(_ea));
    }
    /* 0040109f mov mov.d eax, [ebx + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004010a2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004010a3 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004010a4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004010a5 push push 0x405480 */
    r_esp -= 4; MX32(r_esp) = (0x405480u);
    /* 004010aa call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010acu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010acu; }
    /* 004010ac call call.d [0x405228] */
    { u32 _ea = (0x405228u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010b2u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010b2u; }
    }
    /* 004010b2 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 004010b4 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004010b5 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010b7u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010b7u; }
    /* 004010b7 mov mov.d edx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_edx = (MX32(_ea));
    }
    /* 004010ba mov mov.d ecx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_ecx = (MX32(_ea));
    }
    /* 004010bd push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004010be mov mov.d edx, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_edx = (MX32(_ea));
    }
    /* 004010c1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004010c2 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004010c3 push push 0x4054a0 */
    r_esp -= 4; MX32(r_esp) = (0x4054a0u);
    /* 004010c8 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010cau;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010cau; }
    /* 004010ca call call.d [0x405224] */
    { u32 _ea = (0x405224u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010d0u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010d0u; }
    }
    /* 004010d0 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004010d2 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004010d3 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010d5u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010d5u; }
    /* 004010d5 mov mov.d ebx, [0x405220] */
    { u32 _ea = (0x405220u);
    r_ebx = (M32(_ea));
    }
    /* 004010db mov mov ebp, eax */
    r_ebp = (r_eax);
    /* 004010dd call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010dfu;
    { enum { x_sm_ = 0x18, x_fm_ = 0x21 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010dfu; }
    /* 004010df mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 004010e1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004010e2 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010e4u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x19 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010e4u; }
    /* 004010e4 add add esp, 0x38 */
    r_esp += 0x38u;
    /* 004010e7 cmp cmp ebp, eax */
    { u32 _a = (r_ebp), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004010e9 je je +0x21 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040110c;
    /* 004010eb call call.d [0x405224] */
    { u32 _ea = (0x405224u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010f1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010f1u; }
    }
    /* 004010f1 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004010f3 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004010f4 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4010f6u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x41 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4010f6u; }
    /* 004010f6 mov mov.d ecx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 004010f9 mov mov.d edx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_edx = (MX32(_ea));
    }
    /* 004010fc mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004010ff push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401100 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401101 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401102 push push 0x4054c0 */
    r_esp -= 4; MX32(r_esp) = (0x4054c0u);
    /* 00401107 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401109u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x8 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401109u; }
    /* 00401109 add add esp, 0x14 */
    r_esp += 0x14u;
L_0040110c:
    /* 0040110c call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40110eu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40110eu; }
    /* 0040110e mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00401110 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401111 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401113u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401113u; }
    /* 00401113 mov mov.d edx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_edx = (MX32(_ea));
    }
    /* 00401116 mov mov.d ecx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_ecx = (MX32(_ea));
    }
    /* 00401119 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040111a mov mov.d edx, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_edx = (MX32(_ea));
    }
    /* 0040111d push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040111e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040111f push push 0x4054e0 */
    r_esp -= 4; MX32(r_esp) = (0x4054e0u);
    /* 00401124 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401126u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401126u; }
    /* 00401126 mov mov.d eax, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_eax = (M32(_ea));
    }
    /* 0040112b mov mov.d ecx, [eax + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x1cu;
    r_ecx = (MX32(_ea));
    }
    /* 0040112e mov mov.d ebp, [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 00401134 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401135 lea lea edx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_edx = (_ea);
    }
    /* 00401139 push push 0x40550c */
    r_esp -= 4; MX32(r_esp) = (0x40550cu);
    /* 0040113e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040113f call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401141u;
    { enum { x_sm_ = 0x17, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401141u; }
    /* 00401141 add add esp, 0x20 */
    r_esp += 0x20u;
    /* 00401144 push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 00401146 lea lea eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (_ea);
    }
    /* 0040114a push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 0040114c push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040114d call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401153u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401153u; }
    }
    /* 00401153 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401155 call call.d [0x405214] */
    { u32 _ea = (0x405214u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40115bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40115bu; }
    }
    /* 0040115b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040115c call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401162u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401162u; }
    }
    /* 00401162 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401164 call call.d [0x405210] */
    { u32 _ea = (0x405210u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40116au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40116au; }
    }
    /* 0040116a test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040116c je je +0x16 */
    if (((u32)cc_r == 0)) goto L_00401184;
    /* 0040116e mov mov.d ecx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 00401171 mov mov.d edx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_edx = (MX32(_ea));
    }
    /* 00401174 mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 00401177 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401178 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401179 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040117a push push 0x405514 */
    r_esp -= 4; MX32(r_esp) = (0x405514u);
    /* 0040117f call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401181u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401181u; }
    /* 00401181 add add esp, 0x10 */
    r_esp += 0x10u;
L_00401184:
    /* 00401184 call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40118au;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40118au; }
    }
    /* 0040118a mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 0040118c push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040118d call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40118fu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40118fu; }
    /* 0040118f mov mov.d [esp + 0x14], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_eax);
    }
    /* 00401193 call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401195u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401195u; }
    /* 00401195 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00401197 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401198 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40119au;
    { enum { x_sm_ = 0x4, x_fm_ = 0x5 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40119au; }
    /* 0040119a add add esp, 8 */
    r_esp += 0x8u;
    /* 0040119d cmp cmp.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004011a1 je je +0x77 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040121a;
    /* 004011a3 call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011a9u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011a9u; }
    }
    /* 004011a9 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004011ab push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004011ac call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011aeu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x41 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011aeu; }
    /* 004011ae mov mov.d ecx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 004011b1 mov mov.d edx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_edx = (MX32(_ea));
    }
    /* 004011b4 mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004011b7 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004011b8 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004011b9 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004011ba push push 0x405540 */
    r_esp -= 4; MX32(r_esp) = (0x405540u);
    /* 004011bf call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011c1u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x10 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011c1u; }
    /* 004011c1 mov mov.d ecx, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_ecx = (M32(_ea));
    }
    /* 004011c7 mov mov.d edx, [ecx + 0x44] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x44u;
    r_edx = (MX32(_ea));
    }
    /* 004011ca push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004011cb lea lea eax, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_eax = (_ea);
    }
    /* 004011cf push push 0x40556c */
    r_esp -= 4; MX32(r_esp) = (0x40556cu);
    /* 004011d4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004011d5 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011d7u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011d7u; }
    /* 004011d7 add add esp, 0x20 */
    r_esp += 0x20u;
    /* 004011da push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 004011dc lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 004011e0 push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 004011e2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004011e3 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011e9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011e9u; }
    }
    /* 004011e9 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004011eb call call.d [0x405214] */
    { u32 _ea = (0x405214u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011f1u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011f1u; }
    }
    /* 004011f1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004011f2 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4011f8u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4011f8u; }
    }
    /* 004011f8 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004011fa call call.d [0x405210] */
    { u32 _ea = (0x405210u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401200u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x45 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401200u; }
    }
    /* 00401200 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401202 je je +0x16 */
    if (((u32)cc_r == 0)) goto L_0040121a;
    /* 00401204 mov mov.d edx, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_edx = (MX32(_ea));
    }
    /* 00401207 mov mov.d ecx, [eax + 0x40] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x40u;
    r_ecx = (MX32(_ea));
    }
    /* 0040120a push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040120b mov mov.d edx, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_edx = (MX32(_ea));
    }
    /* 0040120e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040120f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401210 push push 0x405574 */
    r_esp -= 4; MX32(r_esp) = (0x405574u);
    /* 00401215 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401217u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x5 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401217u; }
    /* 00401217 add add esp, 0x10 */
    r_esp += 0x10u;
L_0040121a:
    /* 0040121a mov mov.d ecx, [esp + 0x64] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x64u;
    r_ecx = (MX32(_ea));
    }
    /* 0040121e pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0040121f pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00401220 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 00401221 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00401222 xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00401224 call call +0x2b5f */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x401229u;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x401229u; }
    /* 00401229 add add esp, 0x58 */
    r_esp += 0x58u;
    /* 0040122c ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00401230 ---- */
void XRC_CC xf_00401060(XCtx *c);
void XRC_CC xf_00401230(XCtx *c);
XRC_THUNK(00401230)
void XRC_CC xf_00401230(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x401230u)
    /* 00401230 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401231 mov mov.d edi, [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    r_edi = (MX32(_ea));
    }
    /* 00401235 test test.b [edi + 0x10], 1 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    { u32 _a = (MX8(_ea)), _b = (0x1u), _r = (_a & _b);
      cc_r = _r; 
    }
    }
    /* 00401239 je je +0x5c */
    if (((u8)cc_r == 0)) goto L_00401297;
    /* 0040123b mov mov.d edx, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_edx = (MX32(_ea));
    }
    /* 0040123e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040123f mov mov.d ebx, [0x4050c8] */
    { u32 _ea = (0x4050c8u);
    r_ebx = (M32(_ea));
    }
    /* 00401245 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401246 mov mov.d esi, [edi] */
    { u32 _ea = (r_edi);
    r_esi = (M32(_ea));
    }
    /* 00401248 mov mov.d eax, [esi + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 0040124b mov mov.d ecx, [esi + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x3cu;
    r_ecx = (MX32(_ea));
    }
    /* 0040124e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040124f mov mov.d eax, [esi + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 00401252 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401253 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401254 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401255 push push 0x4055a0 */
    r_esp -= 4; MX32(r_esp) = (0x4055a0u);
    /* 0040125a call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40125cu;
    { enum { x_sm_ = 0x6f, x_fm_ = 0x68 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40125cu; }
    /* 0040125c mov mov.d eax, [esi + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 0040125f mov mov.d edx, [esi + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x3cu;
    r_edx = (MX32(_ea));
    }
    /* 00401262 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401264 shr shr ecx, 0x14 */
    { u32 _a = (r_ecx), _n = (0x14u) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_ecx = (_r); } }
    /* 00401267 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401268 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401269 mov mov.d eax, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 0040126c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040126d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040126e push push 0x4055f8 */
    r_esp -= 4; MX32(r_esp) = (0x4055f8u);
    /* 00401273 call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401275u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x68 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401275u; }
    /* 00401275 mov mov.d eax, [esi + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 00401278 sub sub.d eax, [esi + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x14u;
    { u32 _a = (r_eax), _b = (MX32(_ea)), _r = (_a - _b);
      r_eax = (_r);
    }
    }
    /* 0040127b add add.d eax, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    { u32 _a = (r_eax), _b = (MX32(_ea)), _r = (_a + _b);
      r_eax = (_r);
    }
    }
    /* 0040127e mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401280 sar sar ecx, 0x14 */
    { u32 _a = (r_ecx), _n = (0x14u) & 31; if (_n) { u32 _r = (u32)(((s32)(_a << 0)) >> (_n + 0));  r_ecx = (_r); } }
    /* 00401283 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401284 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401285 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401286 push push 0x40562c */
    r_esp -= 4; MX32(r_esp) = (0x40562cu);
    /* 0040128b call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40128du;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40128du; }
    /* 0040128d add add esp, 0x38 */
    r_esp += 0x38u;
    /* 00401290 call call -0x235 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401295u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALLDK(0x401060u, xf_00401060, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401295u; }
    /* 00401295 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00401296 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
L_00401297:
    /* 00401297 mov mov al, 1 */
    SET8L(r_eax, 0x1u);
    /* 00401299 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0040129a ret ret */
    { enum { x_sm_ = 0x69, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 004012a0 ---- */
void XRC_CC xf_004012a0(XCtx *c);
XRC_THUNK(004012a0)
void XRC_CC xf_004012a0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4012a0u)
    /* 004012a0 cmp cmp.d [0x40a024], 0 */
    { u32 _ea = (0x40a024u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004012a7 jne jne +0x37 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004012e0;
    /* 004012a9 mov mov.d [0x40a024], eax */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_eax);
    }
    /* 004012ae call call.d [0x405144] */
    { u32 _ea = (0x405144u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4012b4u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4012b4u; }
    }
    /* 004012b4 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004012b6 call call.d [0x405148] */
    { u32 _ea = (0x405148u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4012bcu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4012bcu; }
    }
    /* 004012bc mov mov.d ecx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_ecx = (M32(_ea));
    }
    /* 004012c2 cmp cmp.b [ecx], 0 */
    { u32 _ea = (r_ecx);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004012c5 jne jne +0xf */
    if (((u8)cc_a != (u8)cc_b)) goto L_004012d6;
    /* 004012c7 call call.d [0x4053b0] */
    { u32 _ea = (0x4053b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4012cdu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4012cdu; }
    }
    /* 004012cd mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004012cf mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004012d1 mov mov.d eax, [edx + 0x60] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 004012d4 call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4012d6u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x2 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4012d6u; }
L_004012d6:
    /* 004012d6 mov mov.d [0x40a024], 0 */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (0x0u);
    }
L_004012e0:
    /* 004012e0 call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4012e6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x7d }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4012e6u; }
    }
    /* 004012e6 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004012e8 jmp jmp.d [0x405230] */
    { u32 _ea = (0x405230u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 004012f0 ---- */
void XRC_CC xf_004012a0(XCtx *c);
void XRC_CC xf_004012a0(XCtx *c);
void XRC_CC xf_004012f0(XCtx *c);
XRC_THUNK(004012f0)
void XRC_CC xf_004012f0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4012f0u)
    /* 004012f0 cmp cmp.d [0x40a02c], 0 */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004012f7 jne jne +0x19 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401312;
    /* 004012f9 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 004012fb call call.d [0x405370] */
    { u32 _ea = (0x405370u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401301u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x78 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401301u; }
    }
    /* 00401301 mov mov eax, esi */
    r_eax = (r_esi);
    /* 00401303 mov mov.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (0x1u);
    }
    /* 0040130d call call -0x72 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401312u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x7f }; XCALLDK(0x4012a0u, xf_004012a0, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401312u; }
L_00401312:
    /* 00401312 cmp cmp.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401319 jne jne +0x35 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401350;
    /* 0040131b call call.d [0x405024] */
    { u32 _ea = (0x405024u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401321u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401321u; }
    }
    /* 00401321 mov mov.d eax, [0x405034] */
    { u32 _ea = (0x405034u);
    r_eax = (M32(_ea));
    }
    /* 00401326 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401329 jne jne +0x8 */
    if (((u8)cc_a != (u8)cc_b)) goto L_00401333;
    /* 0040132b mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 0040132d call call.d [0x405374] */
    { u32 _ea = (0x405374u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401333u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401333u; }
    }
L_00401333:
    /* 00401333 call call.d [0x40503c] */
    { u32 _ea = (0x40503cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401339u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401339u; }
    }
    /* 00401339 call call.d [0x405030] */
    { u32 _ea = (0x405030u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40133fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x7e }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40133fu; }
    }
    /* 0040133f mov mov.d [0x40a02c], 0 */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (0x0u);
    }
    /* 00401349 mov mov eax, esi */
    r_eax = (r_esi);
    /* 0040134b jmp jmp -0xb0 */
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALLDK(0x4012a0u, xf_004012a0, 0);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
L_00401350:
    /* 00401350 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00401360 ---- */
void XRC_CC xf_00401360(XCtx *c);
u32 XRC_CC xd_00401360(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00401360)
void XRC_CC xf_00401360(XCtx *c) XRC_DWRAP(00401360, 0x0u)
u32 XRC_CC xd_00401360(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x401360u)
    /* 00401360 mov mov al, 1 */
    SET8L(r_eax, 0x1u);
    /* 00401362 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00401370 ---- */
void XRC_CC xf_00401370(XCtx *c);
XRC_THUNK(00401370)
void XRC_CC xf_00401370(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x401370u)
    /* 00401370 mov mov.d eax, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 00401373 mov mov.d ecx, [ecx + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x8u;
    r_ecx = (MX32(_ea));
    }
    /* 00401376 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401377 call call ecx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401379u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(r_ecx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401379u; }
    /* 00401379 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 0040137a ret ret */
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00401380 ---- */
void XRC_CC xf_00401380(XCtx *c);
XRC_THUNK(00401380)
void XRC_CC xf_00401380(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x401380u)
    /* 00401380 mov mov.d eax, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 00401384 cmp cmp eax, 0xb2 */
    { u32 _a = (r_eax), _b = (0xb2u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00401389 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040138a jne jne +0x2b */
    if (((u32)cc_a != (u32)cc_b)) goto L_004013b7;
    /* 0040138c push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 0040138e mov mov.d [0x40a020], 1 */
    { u32 _ea = (0x40a020u);
    M32(_ea) = (0x1u);
    }
    /* 00401398 call call.d [0x405020] */
    { u32 _ea = (0x405020u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40139eu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40139eu; }
    }
    /* 0040139e mov mov esi, eax */
    r_esi = (r_eax);
    /* 004013a0 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004013a1 mov mov.b [esi + 0x8], 1 */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x8u;
    MX8(_ea) = (0x1u);
    }
    /* 004013a5 call call.d [0x405044] */
    { u32 _ea = (0x405044u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4013abu;
    { enum { x_sm_ = 0x20, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4013abu; }
    }
    /* 004013ab push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004013ac call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4013b2u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4013b2u; }
    }
    /* 004013b2 add add esp, 0xc */
    r_esp += 0xcu;
    /* 004013b5 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004013b6 ret ret */
    { enum { x_sm_ = 0x20, x_fm_ = 0x7f }; XRC_RETURN(0); }
L_004013b7:
    /* 004013b7 cmp cmp eax, 0xb1 */
    { u32 _a = (r_eax), _b = (0xb1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004013bc jne jne +0xc */
    if (((u32)cc_a != (u32)cc_b)) goto L_004013ca;
    /* 004013be mov mov.d [0x40a020], 2 */
    { u32 _ea = (0x40a020u);
    M32(_ea) = (0x2u);
    }
    /* 004013c8 jmp jmp +0x11 */
    goto L_004013db;
L_004013ca:
    /* 004013ca cmp cmp eax, 0xb0 */
    { u32 _a = (r_eax), _b = (0xb0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004013cf jne jne +0x29 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004013fa;
    /* 004013d1 mov mov.d [0x40a020], 0 */
    { u32 _ea = (0x40a020u);
    M32(_ea) = (0x0u);
    }
L_004013db:
    /* 004013db push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 004013dd call call.d [0x405020] */
    { u32 _ea = (0x405020u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4013e3u;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4013e3u; }
    }
    /* 004013e3 mov mov esi, eax */
    r_esi = (r_eax);
    /* 004013e5 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004013e6 mov mov.b [esi + 0x8], 0 */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x8u;
    MX8(_ea) = (0x0u);
    }
    /* 004013ea call call.d [0x405044] */
    { u32 _ea = (0x405044u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4013f0u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4013f0u; }
    }
    /* 004013f0 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004013f1 call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4013f7u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x5f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4013f7u; }
    }
    /* 004013f7 add add esp, 0xc */
    r_esp += 0xcu;
L_004013fa:
    /* 004013fa pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004013fb ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00401400 ---- */
void XRC_CC xf_00401060(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00401400(XCtx *c);
XRC_THUNK(00401400)
void XRC_CC xf_00401400(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x401400u)
    /* 00401400 sub sub esp, 0x818 */
    r_esp -= 0x818u;
    /* 00401406 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 0040140b xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040140d mov mov.d [esp + 0x814], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x814u;
    MX32(_ea) = (r_eax);
    }
    /* 00401414 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401415 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00401416 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401417 mov mov esi, ecx */
    r_esi = (r_ecx);
    /* 00401419 mov mov.d ecx, [esi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 0040141c test test ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040141e push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040141f je je +0x1ab */
    if (((u32)cc_r == 0)) goto L_004015d0;
    /* 00401425 call call.d [0x40531c] */
    { u32 _ea = (0x40531cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40142bu;
    { enum { x_sm_ = 0x23, x_fm_ = 0x29 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40142bu; }
    }
    /* 0040142b mov mov edi, eax */
    r_edi = (r_eax);
    /* 0040142d mov mov.d ebp, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_ebp = (u32)(MX32(_ea));
    }
    /* 00401430 test test ebp, ebp */
    { u32 _a = (r_ebp), _b = (r_ebp), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401432 mov mov.d [esp + 0x14], edi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_edi);
    }
    /* 00401436 jle jle +0x67 */
    if (((s32)cc_r <= 0)) goto L_0040149f;
    /* 00401438 mov mov.d ecx, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 0040143b call call.d [0x4053a0] */
    { u32 _ea = (0x4053a0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401441u;
    { enum { x_sm_ = 0x52, x_fm_ = 0x79 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401441u; }
    }
    /* 00401441 mov mov.d eax, [eax + 0x8] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 00401444 xor xor ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 00401446 test test ebp, ebp */
    { u32 _a = (r_ebp), _b = (r_ebp), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401448 mov mov.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    MX32(_ea) = (r_eax);
    }
    /* 0040144c jle jle +0x51 */
    if (((s32)cc_r <= 0)) goto L_0040149f;
    /* 0040144e jmp jmp +0x4 */
    goto L_00401454;
L_00401450:
    /* 00401450 mov mov.d edi, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edi = (MX32(_ea));
    }
L_00401454:
    /* 00401454 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401455 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401457 call call.d [0x405320] */
    { u32 _ea = (0x405320u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40145du;
    { enum { x_sm_ = 0x4b, x_fm_ = 0x39 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40145du; }
    }
    /* 0040145d mov mov edi, eax */
    r_edi = (r_eax);
    /* 0040145f test test edi, edi */
    { u32 _a = (r_edi), _b = (r_edi), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401461 je je +0x35 */
    if (((u32)cc_r == 0)) goto L_00401498;
    /* 00401463 mov mov.d ecx, [0x405324] */
    { u32 _ea = (0x405324u);
    r_ecx = (M32(_ea));
    }
    /* 00401469 mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 0040146b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040146c mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 0040146e call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401474u;
    { enum { x_sm_ = 0x43, x_fm_ = 0x79 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401474u; }
    }
    /* 00401474 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401476 je je +0x20 */
    if (((u8)cc_r == 0)) goto L_00401498;
    /* 00401478 mov mov.d ecx, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 0040147b push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040147c call call.d [0x4053a4] */
    { u32 _ea = (0x4053a4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401482u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401482u; }
    }
    /* 00401482 mov mov.d edx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_edx = (MX32(_ea));
    }
    /* 00401486 mov mov.d ecx, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00401489 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040148a call call.d [0x4053a0] */
    { u32 _ea = (0x4053a0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401490u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401490u; }
    }
    /* 00401490 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401492 call call.d [0x40532c] */
    { u32 _ea = (0x40532cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401498u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x79 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401498u; }
    }
L_00401498:
    /* 00401498 add add ebx, 1 */
    { u32 _a = (r_ebx), _b = (0x1u), _r = (_a + _b);
      r_ebx = (_r);
    }
    /* 0040149b cmp cmp ebx, ebp */
    { u32 _a = (r_ebx), _b = (r_ebp), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040149d jl jl -0x4f */
    if (((s32)cc_a < (s32)cc_b)) goto L_00401450;
L_0040149f:
    /* 0040149f mov mov.d eax, [0x40501c] */
    { u32 _ea = (0x40501cu);
    r_eax = (M32(_ea));
    }
    /* 004014a4 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004014a6 mov mov.d ecx, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 004014a9 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004014aa call call.d [0x40537c] */
    { u32 _ea = (0x40537cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014b0u;
    { enum { x_sm_ = 0x5b, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014b0u; }
    }
    /* 004014b0 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004014b2 call call.d [0x405378] */
    { u32 _ea = (0x405378u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014b8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014b8u; }
    }
    /* 004014b8 call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014beu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014beu; }
    }
    /* 004014be mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004014c0 call call.d [0x405330] */
    { u32 _ea = (0x405330u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014c6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014c6u; }
    }
    /* 004014c6 mov mov.d ecx, [esi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x8u;
    r_ecx = (MX32(_ea));
    }
    /* 004014c9 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004014ca push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004014cb lea lea edx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_edx = (_ea);
    }
    /* 004014cf push push 0x40564c */
    r_esp -= 4; MX32(r_esp) = (0x40564cu);
    /* 004014d4 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004014d5 call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014dbu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014dbu; }
    }
    /* 004014db mov mov.d ecx, [esi + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 004014de mov mov.d eax, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 004014e1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004014e2 lea lea edx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_edx = (_ea);
    }
    /* 004014e6 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004014e7 mov mov.d [0x40a024], eax */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_eax);
    }
    /* 004014ec call call.d [0x405334] */
    { u32 _ea = (0x405334u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014f2u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014f2u; }
    }
    /* 004014f2 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004014f4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004014f5 add add esi, 0x18 */
    { u32 _a = (r_esi), _b = (0x18u), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 004014f8 call call.d [0x40524c] */
    { u32 _ea = (0x40524cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4014feu;
    { enum { x_sm_ = 0x21, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4014feu; }
    }
    /* 004014fe push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004014ff push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401500 call call.d [0x405250] */
    { u32 _ea = (0x405250u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401506u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401506u; }
    }
    /* 00401506 mov mov.d edi, [0x405338] */
    { u32 _ea = (0x405338u);
    r_edi = (M32(_ea));
    }
    /* 0040150c add add esp, 0x24 */
    r_esp += 0x24u;
    /* 0040150f lea lea ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (_ea);
    }
    /* 00401513 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401514 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00401518 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40151au;
    { enum { x_sm_ = 0x42, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40151au; }
    /* 0040151a mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 0040151c lea lea edx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_edx = (_ea);
    }
    /* 00401520 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401521 lea lea eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (_ea);
    }
    /* 00401525 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401526 call call.d [0x40533c] */
    { u32 _ea = (0x40533cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40152cu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40152cu; }
    }
    /* 0040152c mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 0040152e cmp cmp.d ecx, [0x40a028] */
    { u32 _ea = (0x40a028u);
    { u32 _a = (r_ecx), _b = (M32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401534 lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 00401538 setne setne bl */
    SET8L(r_ebx, (u32)(((u32)cc_a != (u32)cc_b)));
    /* 0040153b call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401541u;
    { enum { x_sm_ = 0xa, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401541u; }
    }
    /* 00401541 test test bl, bl */
    { u32 _a = ((r_ebx & 0xffu)), _b = ((r_ebx & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401543 je je +0xe */
    if (((u8)cc_r == 0)) goto L_00401553;
    /* 00401545 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401547 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401548 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40154eu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x63 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40154eu; }
    }
    /* 0040154e add add esp, 8 */
    r_esp += 0x8u;
    /* 00401551 jmp jmp +0x73 */
    goto L_004015c6;
L_00401553:
    /* 00401553 push push 0x40566c */
    r_esp -= 4; MX32(r_esp) = (0x40566cu);
    /* 00401558 lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 0040155c call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40155eu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40155eu; }
    /* 0040155e push push 0x405678 */
    r_esp -= 4; MX32(r_esp) = (0x405678u);
    /* 00401563 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00401567 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401569u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401569u; }
    /* 00401569 mov mov.d esi, [esi] */
    { u32 _ea = (r_esi);
    r_esi = (M32(_ea));
    }
    /* 0040156b lea lea edx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edx = (_ea);
    }
    /* 0040156f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401570 lea lea eax, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_eax = (_ea);
    }
    /* 00401574 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401575 lea lea ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (_ea);
    }
    /* 00401579 call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40157fu;
    { enum { x_sm_ = 0x27, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40157fu; }
    }
    /* 0040157f mov mov edi, eax */
    r_edi = (r_eax);
    /* 00401581 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401587u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x43 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401587u; }
    }
    /* 00401587 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401589 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040158a push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040158b mov mov ecx, esp */
    r_ecx = (r_esp);
    /* 0040158d push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040158e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040158f mov mov ebx, eax */
    r_ebx = (r_eax);
    /* 00401591 call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401597u;
    { enum { x_sm_ = 0xa, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401597u; }
    }
    /* 00401597 add add esp, 8 */
    r_esp += 0x8u;
    /* 0040159a push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040159b lea lea edx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_edx = (_ea);
    }
    /* 0040159f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004015a0 mov mov ecx, ebx */
    r_ecx = (r_ebx);
    /* 004015a2 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015a8u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4015a8u; }
    }
    /* 004015a8 lea lea ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (_ea);
    }
    /* 004015ac call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015b2u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4015b2u; }
    }
    /* 004015b2 lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 004015b6 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015bcu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4015bcu; }
    }
    /* 004015bc lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 004015c0 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015c6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x23 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4015c6u; }
    }
L_004015c6:
    /* 004015c6 mov mov.d [0x40a024], 0 */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (0x0u);
    }
L_004015d0:
    /* 004015d0 call call -0x575 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015d5u;
    { enum { x_sm_ = 0x23, x_fm_ = 0x5 }; XCALLDK(0x401060u, xf_00401060, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4015d5u; }
    /* 004015d5 mov mov.d ecx, [esp + 0x824] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x824u;
    r_ecx = (MX32(_ea));
    }
    /* 004015dc pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 004015dd pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004015de pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 004015df pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 004015e0 xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 004015e2 call call +0x27a1 */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x4015e7u;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x4015e7u; }
    /* 004015e7 add add esp, 0x818 */
    r_esp += 0x818u;
    /* 004015ed ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 004015f0 ---- */
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_004015f0(XCtx *c);
XRC_THUNK(004015f0)
void XRC_CC xf_004015f0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4015f0u)
    /* 004015f0 sub sub esp, 0x930 */
    r_esp -= 0x930u;
    /* 004015f6 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 004015fb xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004015fd mov mov.d [esp + 0x92c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x92cu;
    MX32(_ea) = (r_eax);
    }
    /* 00401604 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401605 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00401606 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401607 mov mov.d esi, [esp + 0x940] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x940u;
    r_esi = (MX32(_ea));
    }
    /* 0040160e push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040160f call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401615u;
    { enum { x_sm_ = 0x21, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401615u; }
    }
    /* 00401615 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401617 call call.d [0x405330] */
    { u32 _ea = (0x405330u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40161du;
    { enum { x_sm_ = 0x2, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40161du; }
    }
    /* 0040161d mov mov.d ecx, [esi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x8u;
    r_ecx = (MX32(_ea));
    }
    /* 00401620 mov mov.d edi, [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    r_edi = (M32(_ea));
    }
    /* 00401626 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401627 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401628 lea lea edx, [esp + 0x144] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x144u;
    r_edx = (_ea);
    }
    /* 0040162f push push 0x405684 */
    r_esp -= 4; MX32(r_esp) = (0x405684u);
    /* 00401634 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401635 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401637u;
    { enum { x_sm_ = 0x46, x_fm_ = 0x1 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401637u; }
    /* 00401637 mov mov.d [esp + 0x2c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    MX32(_ea) = (r_eax);
    }
    /* 0040163b call call.d [0x4052e8] */
    { u32 _ea = (0x4052e8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401641u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401641u; }
    }
    /* 00401641 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00401643 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401644 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40164au;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40164au; }
    }
    /* 0040164a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040164b lea lea ecx, [esp + 0x50] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x50u;
    r_ecx = (_ea);
    }
    /* 0040164f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401650 call call.d [0x405334] */
    { u32 _ea = (0x405334u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401656u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401656u; }
    }
    /* 00401656 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00401658 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401659 call call.d [0x40524c] */
    { u32 _ea = (0x40524cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40165fu;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40165fu; }
    }
    /* 0040165f mov mov.d ebp, [0x405338] */
    { u32 _ea = (0x405338u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 00401665 mov mov ebx, eax */
    r_ebx = (r_eax);
    /* 00401667 add add esp, 0x20 */
    r_esp += 0x20u;
    /* 0040166a lea lea eax, [esp + 0x13c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x13cu;
    r_eax = (_ea);
    }
    /* 00401671 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401672 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00401676 mov mov.d [esp + 0x34], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040167a call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40167cu;
    { enum { x_sm_ = 0x1b, x_fm_ = 0x8 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40167cu; }
    /* 0040167c lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 00401680 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401681 lea lea edx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_edx = (_ea);
    }
    /* 00401685 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401686 mov mov ecx, ebx */
    r_ecx = (r_ebx);
    /* 00401688 call call.d [0x40533c] */
    { u32 _ea = (0x40533cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40168eu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40168eu; }
    }
    /* 0040168e mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00401690 cmp cmp.d eax, [0x40a028] */
    { u32 _ea = (0x40a028u);
    { u32 _a = (r_eax), _b = (M32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401696 lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 0040169a sete sete bl */
    SET8L(r_ebx, (u32)(((u32)cc_a == (u32)cc_b)));
    /* 0040169d call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016a3u;
    { enum { x_sm_ = 0xb, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016a3u; }
    }
    /* 004016a3 test test bl, bl */
    { u32 _a = ((r_ebx & 0xffu)), _b = ((r_ebx & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004016a5 je je +0x1fd */
    if (((u8)cc_r == 0)) goto L_004018a8;
    /* 004016ab mov mov.d ecx, [esi + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x30u;
    r_ecx = (MX32(_ea));
    }
    /* 004016ae push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004016af lea lea edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (_ea);
    }
    /* 004016b3 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004016b4 call call.d [0x4052ec] */
    { u32 _ea = (0x4052ecu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016bau;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016bau; }
    }
    /* 004016ba mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004016bc call call.d [0x4052f0] */
    { u32 _ea = (0x4052f0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016c2u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016c2u; }
    }
    /* 004016c2 mov mov.d ebx, [eax] */
    { u32 _ea = (r_eax);
    r_ebx = (M32(_ea));
    }
    /* 004016c4 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 004016c8 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016ceu;
    { enum { x_sm_ = 0xa, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016ceu; }
    }
    /* 004016ce test test ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004016d0 je je +0x32 */
    if (((u32)cc_r == 0)) goto L_00401704;
    /* 004016d2 add add ebx, 0x11 */
    { u32 _a = (r_ebx), _b = (0x11u), _r = (_a + _b);
      r_ebx = (_r);
    }
    /* 004016d5 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004016d6 lea lea eax, [esp + 0x40] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x40u;
    r_eax = (_ea);
    }
    /* 004016da push push 0x4056a4 */
    r_esp -= 4; MX32(r_esp) = (0x4056a4u);
    /* 004016df push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004016e0 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016e2u;
    { enum { x_sm_ = 0x9, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016e2u; }
    /* 004016e2 lea lea ecx, [esp + 0x48] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    r_ecx = (_ea);
    }
    /* 004016e6 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004016e7 call call.d [0x4052f4] */
    { u32 _ea = (0x4052f4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4016edu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4016edu; }
    }
    /* 004016ed mov mov.d edx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_edx = (MX32(_ea));
    }
    /* 004016f1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004016f2 lea lea eax, [esp + edx + 0x150] */
    { XEA_T _ea = (XEA_T)((u32)(r_esp + r_edx)) + 0x150u;
    r_eax = (_ea);
    }
    /* 004016f9 push push 0x4056ac */
    r_esp -= 4; MX32(r_esp) = (0x4056acu);
    /* 004016fe push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004016ff call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401701u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401701u; }
    /* 00401701 add add esp, 0x1c */
    r_esp += 0x1cu;
L_00401704:
    /* 00401704 mov mov.d ecx, [esi + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x2cu;
    r_ecx = (MX32(_ea));
    }
    /* 00401707 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401708 lea lea edx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_edx = (_ea);
    }
    /* 0040170c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040170d call call.d [0x4052f8] */
    { u32 _ea = (0x4052f8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401713u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401713u; }
    }
    /* 00401713 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00401715 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401716 call call.d [0x405254] */
    { u32 _ea = (0x405254u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40171cu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40171cu; }
    }
    /* 0040171c mov mov edi, eax */
    r_edi = (r_eax);
    /* 0040171e mov mov.d [edi + 0x854], -1 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x854u;
    MX32(_ea) = (0xffffffffu);
    }
    /* 00401728 mov mov.d eax, [esi + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x24u;
    r_eax = (MX32(_ea));
    }
    /* 0040172b add add esp, 0xc */
    r_esp += 0xcu;
    /* 0040172e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040172f lea lea ecx, [edi + 0x86c] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x86cu;
    r_ecx = (_ea);
    }
    /* 00401735 mov mov.d [esp + 0x18], edi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_edi);
    }
    /* 00401739 call call.d [0x4052fc] */
    { u32 _ea = (0x4052fcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40173fu;
    { enum { x_sm_ = 0x43, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40173fu; }
    }
    /* 0040173f mov mov.d ecx, [esi + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 00401742 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401743 lea lea edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (_ea);
    }
    /* 00401747 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401748 call call.d [0x405300] */
    { u32 _ea = (0x405300u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40174eu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40174eu; }
    }
    /* 0040174e mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00401750 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401751 lea lea ebx, [esi + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0xcu;
    r_ebx = (_ea);
    }
    /* 00401754 call call.d [0x405258] */
    { u32 _ea = (0x405258u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40175au;
    { enum { x_sm_ = 0x9, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40175au; }
    }
    /* 0040175a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040175b push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040175c call call.d [0x405250] */
    { u32 _ea = (0x405250u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401762u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401762u; }
    }
    /* 00401762 mov mov.d ecx, [esi + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 00401765 mov mov.d eax, [ebx] */
    { u32 _ea = (r_ebx);
    r_eax = (M32(_ea));
    }
    /* 00401767 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 0040176a push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040176b push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 0040176d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040176e lea lea edx, [esp + 0x148] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x148u;
    r_edx = (_ea);
    }
    /* 00401775 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401776 lea lea eax, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_eax = (_ea);
    }
    /* 0040177a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040177b mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 0040177d call call.d [0x405304] */
    { u32 _ea = (0x405304u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401783u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401783u; }
    }
    /* 00401783 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00401785 cmp cmp.d ecx, [0x40a028] */
    { u32 _ea = (0x40a028u);
    { u32 _a = (r_ecx), _b = (M32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040178b je je +0x27 */
    if (((u32)cc_a == (u32)cc_b)) goto L_004017b4;
    /* 0040178d mov mov.d eax, [ebx] */
    { u32 _ea = (r_ebx);
    r_eax = (M32(_ea));
    }
    /* 0040178f push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401790 lea lea edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (_ea);
    }
    /* 00401794 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401795 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40179bu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40179bu; }
    }
    /* 0040179b mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040179d call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017a3u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017a3u; }
    }
    /* 004017a3 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 004017a5 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004017a6 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017acu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x48 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017acu; }
    }
    /* 004017ac add add esp, 8 */
    r_esp += 0x8u;
    /* 004017af jmp jmp +0xc7 */
    goto L_0040187b;
L_004017b4:
    /* 004017b4 mov mov.d ecx, [ebx] */
    { u32 _ea = (r_ebx);
    r_ecx = (M32(_ea));
    }
    /* 004017b6 xor xor edi, edi */
    { u32 _a = (r_edi), _b = (r_edi), _r = (_a ^ _b);
      r_edi = (_r);
    }
    /* 004017b8 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017beu;
    { enum { x_sm_ = 0x42, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017beu; }
    }
    /* 004017be test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004017c0 jbe jbe +0xb1 */
    if (((u32)cc_r == 0)) goto L_00401877;
L_004017c6:
    /* 004017c6 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004017c7 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004017c8 lea lea eax, [esp + 0x44] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x44u;
    r_eax = (_ea);
    }
    /* 004017cc push push 0x4056b4 */
    r_esp -= 4; MX32(r_esp) = (0x4056b4u);
    /* 004017d1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004017d2 call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017d8u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017d8u; }
    }
    /* 004017d8 add add esp, 0x10 */
    r_esp += 0x10u;
    /* 004017db lea lea ecx, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_ecx = (_ea);
    }
    /* 004017df push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004017e0 lea lea ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (_ea);
    }
    /* 004017e4 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017e6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017e6u; }
    /* 004017e6 push push 0x4056c4 */
    r_esp -= 4; MX32(r_esp) = (0x4056c4u);
    /* 004017eb lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 004017ef call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4017f1u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4017f1u; }
    /* 004017f1 lea lea edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (_ea);
    }
    /* 004017f5 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004017f6 lea lea eax, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_eax = (_ea);
    }
    /* 004017fa push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004017fb lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 004017ff call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401805u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401805u; }
    }
    /* 00401805 lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 00401809 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40180fu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40180fu; }
    }
    /* 0040180f lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 00401813 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401819u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401819u; }
    }
    /* 00401819 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40181fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40181fu; }
    }
    /* 0040181f push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00401821 lea lea ecx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_ecx = (_ea);
    }
    /* 00401825 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401826 mov mov edx, ecx */
    r_edx = (r_ecx);
    /* 00401828 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401829 lea lea eax, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_eax = (_ea);
    }
    /* 0040182d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040182e call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401834u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401834u; }
    }
    /* 00401834 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00401836 add add esp, 4 */
    r_esp += 0x4u;
    /* 00401839 mov mov ecx, esp */
    r_ecx = (r_esp);
    /* 0040183b mov mov.d [ecx], edx */
    { u32 _ea = (r_ecx);
    M32(_ea) = (r_edx);
    }
    /* 0040183d mov mov.d ecx, [ebx] */
    { u32 _ea = (r_ebx);
    r_ecx = (M32(_ea));
    }
    /* 0040183f push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401840 call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401846u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401846u; }
    }
    /* 00401846 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401847 lea lea eax, [esp + 0x44] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x44u;
    r_eax = (_ea);
    }
    /* 0040184b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040184c call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401852u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401852u; }
    }
    /* 00401852 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401854 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40185au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40185au; }
    }
    /* 0040185a lea lea ecx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_ecx = (_ea);
    }
    /* 0040185e call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401864u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x48 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401864u; }
    }
    /* 00401864 mov mov.d ecx, [ebx] */
    { u32 _ea = (r_ebx);
    r_ecx = (M32(_ea));
    }
    /* 00401866 add add edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 00401869 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40186fu;
    { enum { x_sm_ = 0x42, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40186fu; }
    }
    /* 0040186f cmp cmp edi, eax */
    { u32 _a = (r_edi), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00401871 jb jb -0xb1 */
    if (((u32)cc_a < (u32)cc_b)) goto L_004017c6;
L_00401877:
    /* 00401877 mov mov.d edi, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edi = (MX32(_ea));
    }
L_0040187b:
    /* 0040187b push push 0x4056d0 */
    r_esp -= 4; MX32(r_esp) = (0x4056d0u);
    /* 00401880 call call.d [0x4052f4] */
    { u32 _ea = (0x4052f4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401886u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401886u; }
    }
    /* 00401886 mov mov.d ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (MX32(_ea));
    }
    /* 0040188a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040188b lea lea edx, [esp + ecx + 0x144] */
    { XEA_T _ea = (XEA_T)((u32)(r_esp + r_ecx)) + 0x144u;
    r_edx = (_ea);
    }
    /* 00401892 push push 0x4056dc */
    r_esp -= 4; MX32(r_esp) = (0x4056dcu);
    /* 00401897 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401898 call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40189eu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40189eu; }
    }
    /* 0040189e push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040189f call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018a5u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018a5u; }
    }
    /* 004018a5 add add esp, 0x14 */
    r_esp += 0x14u;
L_004018a8:
    /* 004018a8 mov mov.d eax, [esi + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x2cu;
    r_eax = (MX32(_ea));
    }
    /* 004018ab push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004018ac lea lea ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (_ea);
    }
    /* 004018b0 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004018b1 call call.d [0x4052f8] */
    { u32 _ea = (0x4052f8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018b7u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018b7u; }
    }
    /* 004018b7 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004018b9 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004018ba call call.d [0x405254] */
    { u32 _ea = (0x405254u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018c0u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018c0u; }
    }
    /* 004018c0 mov mov edi, eax */
    r_edi = (r_eax);
    /* 004018c2 mov mov.d [edi + 0x854], -1 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x854u;
    MX32(_ea) = (0xffffffffu);
    }
    /* 004018cc mov mov.d eax, [esi + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x24u;
    r_eax = (MX32(_ea));
    }
    /* 004018cf add add esp, 0xc */
    r_esp += 0xcu;
    /* 004018d2 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004018d3 lea lea ecx, [edi + 0x86c] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x86cu;
    r_ecx = (_ea);
    }
    /* 004018d9 call call.d [0x4052fc] */
    { u32 _ea = (0x4052fcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018dfu;
    { enum { x_sm_ = 0x43, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018dfu; }
    }
    /* 004018df mov mov.d ecx, [esi + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 004018e2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004018e3 lea lea edx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_edx = (_ea);
    }
    /* 004018e7 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004018e8 call call.d [0x405300] */
    { u32 _ea = (0x405300u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018eeu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018eeu; }
    }
    /* 004018ee mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004018f0 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004018f1 lea lea ebx, [esi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x10u;
    r_ebx = (_ea);
    }
    /* 004018f4 call call.d [0x405258] */
    { u32 _ea = (0x405258u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4018fau;
    { enum { x_sm_ = 0x9, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4018fau; }
    }
    /* 004018fa push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004018fb push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004018fc call call.d [0x405250] */
    { u32 _ea = (0x405250u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401902u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401902u; }
    }
    /* 00401902 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 00401905 push push 0x4056e4 */
    r_esp -= 4; MX32(r_esp) = (0x4056e4u);
    /* 0040190a lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 0040190e call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401910u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401910u; }
    /* 00401910 push push 0x4056f0 */
    r_esp -= 4; MX32(r_esp) = (0x4056f0u);
    /* 00401915 lea lea ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (_ea);
    }
    /* 00401919 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40191bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40191bu; }
    /* 0040191b mov mov.d ecx, [ebx] */
    { u32 _ea = (r_ebx);
    r_ecx = (M32(_ea));
    }
    /* 0040191d lea lea edx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edx = (_ea);
    }
    /* 00401921 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401922 lea lea eax, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_eax = (_ea);
    }
    /* 00401926 mov mov.d [esp + 0x14], ecx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_ecx);
    }
    /* 0040192a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040192b lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 0040192f call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401935u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401935u; }
    }
    /* 00401935 mov mov.d [esp + 0x18], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_eax);
    }
    /* 00401939 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40193fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x3 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40193fu; }
    }
    /* 0040193f push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401941 mov mov.d [esp + 0x28], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    MX32(_ea) = (r_eax);
    }
    /* 00401945 mov mov.d eax, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_eax = (MX32(_ea));
    }
    /* 00401949 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040194a push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040194b mov mov ecx, esp */
    r_ecx = (r_esp);
    /* 0040194d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040194e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040194f call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401955u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401955u; }
    }
    /* 00401955 mov mov.d edx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_edx = (MX32(_ea));
    }
    /* 00401959 mov mov.d ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (MX32(_ea));
    }
    /* 0040195d add add esp, 8 */
    r_esp += 0x8u;
    /* 00401960 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401961 lea lea eax, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_eax = (_ea);
    }
    /* 00401965 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401966 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40196cu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40196cu; }
    }
    /* 0040196c lea lea ecx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_ecx = (_ea);
    }
    /* 00401970 call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401976u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401976u; }
    }
    /* 00401976 lea lea ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (_ea);
    }
    /* 0040197a call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401980u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401980u; }
    }
    /* 00401980 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00401984 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40198au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40198au; }
    }
    /* 0040198a mov mov.d ecx, [esi + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 0040198d mov mov.d eax, [ebx] */
    { u32 _ea = (r_ebx);
    r_eax = (M32(_ea));
    }
    /* 0040198f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401990 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00401992 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401993 lea lea edx, [esp + 0x148] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x148u;
    r_edx = (_ea);
    }
    /* 0040199a push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040199b lea lea eax, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_eax = (_ea);
    }
    /* 0040199f push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004019a0 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 004019a2 call call.d [0x405304] */
    { u32 _ea = (0x405304u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019a8u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019a8u; }
    }
    /* 004019a8 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 004019aa cmp cmp.d ecx, [0x40a028] */
    { u32 _ea = (0x40a028u);
    { u32 _a = (r_ecx), _b = (M32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004019b0 je je +0x22 */
    if (((u32)cc_a == (u32)cc_b)) goto L_004019d4;
    /* 004019b2 mov mov.d eax, [ebx] */
    { u32 _ea = (r_ebx);
    r_eax = (M32(_ea));
    }
    /* 004019b4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004019b5 lea lea edx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_edx = (_ea);
    }
    /* 004019b9 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004019ba call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019c0u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019c0u; }
    }
    /* 004019c0 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004019c2 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019c8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019c8u; }
    }
    /* 004019c8 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 004019ca push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004019cb call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019d1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019d1u; }
    }
    /* 004019d1 add add esp, 8 */
    r_esp += 0x8u;
L_004019d4:
    /* 004019d4 mov mov.d ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (MX32(_ea));
    }
    /* 004019d8 call call.d [0x405314] */
    { u32 _ea = (0x405314u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019deu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019deu; }
    }
    /* 004019de test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004019e0 je je +0xf1 */
    if (((u32)cc_r == 0)) goto L_00401ad7;
    /* 004019e6 mov mov.d ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (MX32(_ea));
    }
    /* 004019ea call call.d [0x405318] */
    { u32 _ea = (0x405318u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4019f0u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x60 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4019f0u; }
    }
    /* 004019f0 add add esi, 0xc */
    { u32 _a = (r_esi), _b = (0xcu), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 004019f3 mov mov.d [esp + 0x1c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    MX32(_ea) = (r_esi);
    }
    /* 004019f7 mov mov.d esi, [esi] */
    { u32 _ea = (r_esi);
    r_esi = (M32(_ea));
    }
    /* 004019f9 test test esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004019fb je je +0xd6 */
    if (((u32)cc_r == 0)) goto L_00401ad7;
    /* 00401a01 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401a03 mov mov.d [esp + 0x10], 0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    MX32(_ea) = (0x0u);
    }
    /* 00401a0b call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a11u;
    { enum { x_sm_ = 0x22, x_fm_ = 0x39 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a11u; }
    }
    /* 00401a11 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401a13 jbe jbe +0x34 */
    if (((u32)cc_r == 0)) goto L_00401a49;
L_00401a15:
    /* 00401a15 mov mov.d eax, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 00401a19 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401a1a mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401a1c call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a22u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a22u; }
    }
    /* 00401a22 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401a23 lea lea ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (_ea);
    }
    /* 00401a27 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401a28 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a2eu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a2eu; }
    }
    /* 00401a2e mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401a30 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a36u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a36u; }
    }
    /* 00401a36 add add.d [esp + 0x10], 1 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (0x1u), _r = (_a + _b);
      MX32(_ea) = (_r);
    }
    }
    /* 00401a3b mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401a3d call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a43u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x39 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a43u; }
    }
    /* 00401a43 cmp cmp.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401a47 jb jb -0x34 */
    if (((u32)cc_a < (u32)cc_b)) goto L_00401a15;
L_00401a49:
    /* 00401a49 cmp cmp.d [ebx], 0 */
    { u32 _ea = (r_ebx);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401a4c jne jne +0x12 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401a60;
    /* 00401a4e mov mov.d edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (MX32(_ea));
    }
    /* 00401a52 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401a54 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401a55 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a5bu;
    { enum { x_sm_ = 0x4, x_fm_ = 0x50 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a5bu; }
    }
    /* 00401a5b add add esp, 8 */
    r_esp += 0x8u;
    /* 00401a5e jmp jmp +0x77 */
    goto L_00401ad7;
L_00401a60:
    /* 00401a60 push push 0x4056fc */
    r_esp -= 4; MX32(r_esp) = (0x4056fcu);
    /* 00401a65 lea lea ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (_ea);
    }
    /* 00401a69 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a6bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a6bu; }
    /* 00401a6b push push 0x405708 */
    r_esp -= 4; MX32(r_esp) = (0x405708u);
    /* 00401a70 lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 00401a74 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a76u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a76u; }
    /* 00401a76 mov mov.d eax, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_eax = (MX32(_ea));
    }
    /* 00401a7a mov mov.d ebx, [eax] */
    { u32 _ea = (r_eax);
    r_ebx = (M32(_ea));
    }
    /* 00401a7c lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 00401a80 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401a81 lea lea edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (_ea);
    }
    /* 00401a85 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401a86 lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 00401a8a call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a90u;
    { enum { x_sm_ = 0xf, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a90u; }
    }
    /* 00401a90 mov mov esi, eax */
    r_esi = (r_eax);
    /* 00401a92 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401a98u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x23 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401a98u; }
    }
    /* 00401a98 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401a9a push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401a9b push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401a9c mov mov ebp, eax */
    r_ebp = (r_eax);
    /* 00401a9e mov mov eax, esp */
    r_eax = (r_esp);
    /* 00401aa0 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401aa1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401aa2 call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401aa8u;
    { enum { x_sm_ = 0x11, x_fm_ = 0x18 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401aa8u; }
    }
    /* 00401aa8 add add esp, 8 */
    r_esp += 0x8u;
    /* 00401aab push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401aac lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 00401ab0 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401ab1 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00401ab3 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ab9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ab9u; }
    }
    /* 00401ab9 lea lea ecx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_ecx = (_ea);
    }
    /* 00401abd call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ac3u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ac3u; }
    }
    /* 00401ac3 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00401ac7 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401acdu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401acdu; }
    }
    /* 00401acd lea lea ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (_ea);
    }
    /* 00401ad1 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ad7u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ad7u; }
    }
L_00401ad7:
    /* 00401ad7 mov mov.d esi, [0x405238] */
    { u32 _ea = (0x405238u);
    r_esi = (M32(_ea));
    }
    /* 00401add push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401ade call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ae0u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x20 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ae0u; }
    /* 00401ae0 mov mov.d edx, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_edx = (MX32(_ea));
    }
    /* 00401ae4 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401ae5 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ae7u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x5 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ae7u; }
    /* 00401ae7 mov mov.d ecx, [esp + 0x944] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x944u;
    r_ecx = (MX32(_ea));
    }
    /* 00401aee add add esp, 8 */
    r_esp += 0x8u;
    /* 00401af1 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00401af2 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00401af3 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 00401af4 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00401af5 xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00401af7 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401af9 call call +0x228a */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x401afeu;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x401afeu; }
    /* 00401afe add add esp, 0x930 */
    r_esp += 0x930u;
    /* 00401b04 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00401b10 ---- */
void XRC_CC xf_00403da0(XCtx *c);
void XRC_CC xf_00403d82(XCtx *c);
void XRC_CC xf_00403d82(XCtx *c);
void XRC_CC xf_004012f0(XCtx *c);
void XRC_CC xf_00401060(XCtx *c);
void XRC_CC xf_004015f0(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00401b10(XCtx *c);
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00401b10)
void XRC_CC xf_00401b10(XCtx *c) XRC_DWRAP(00401b10, 0x0u)
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x401b10u)
    /* 00401b10 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00401b11 mov mov ebp, esp */
    r_ebp = (r_esp);
    /* 00401b13 sub sub esp, 0x18 */
    r_esp -= 0x18u;
    /* 00401b16 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 00401b1b xor xor eax, ebp */
    { u32 _a = (r_eax), _b = (r_ebp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401b1d mov mov.d [ebp - 0x4], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (r_eax);
    }
    /* 00401b20 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401b21 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401b22 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401b23 mov mov edi, ecx */
    r_edi = (r_ecx);
    /* 00401b25 mov mov.d eax, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 00401b28 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b2a mov mov.d [ebp - 0x10], edi */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    MX32(_ea) = (r_edi);
    }
    /* 00401b2d je je +0x53 */
    if (((u32)cc_r == 0)) goto L_00401b82;
    /* 00401b2f mov mov.d esi, [0x40511c] */
    { u32 _ea = (0x40511cu);
    r_esi = (M32(_ea));
    }
    /* 00401b35 push push 0x405714 */
    r_esp -= 4; MX32(r_esp) = (0x405714u);
    /* 00401b3a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401b3b call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b3du;
    { enum { x_sm_ = 0x77, x_fm_ = 0x75 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b3du; }
    /* 00401b3d add add esp, 8 */
    r_esp += 0x8u;
    /* 00401b40 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b42 je je +0x3e */
    if (((u32)cc_r == 0)) goto L_00401b82;
    /* 00401b44 mov mov.d eax, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 00401b47 push push 0x405728 */
    r_esp -= 4; MX32(r_esp) = (0x405728u);
    /* 00401b4c push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401b4d call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b4fu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x75 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b4fu; }
    /* 00401b4f add add esp, 8 */
    r_esp += 0x8u;
    /* 00401b52 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b54 je je +0x2c */
    if (((u32)cc_r == 0)) goto L_00401b82;
    /* 00401b56 mov mov.d ecx, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_ecx = (MX32(_ea));
    }
    /* 00401b59 push push 0x405734 */
    r_esp -= 4; MX32(r_esp) = (0x405734u);
    /* 00401b5e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401b5f call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b61u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x75 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b61u; }
    /* 00401b61 add add esp, 8 */
    r_esp += 0x8u;
    /* 00401b64 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b66 je je +0x1a */
    if (((u32)cc_r == 0)) goto L_00401b82;
    /* 00401b68 mov mov.d edx, [edi + 0x8] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    r_edx = (MX32(_ea));
    }
    /* 00401b6b push push 0x405744 */
    r_esp -= 4; MX32(r_esp) = (0x405744u);
    /* 00401b70 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401b71 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b73u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x75 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b73u; }
    /* 00401b73 add add esp, 8 */
    r_esp += 0x8u;
    /* 00401b76 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b78 je je +0x8 */
    if (((u32)cc_r == 0)) goto L_00401b82;
    /* 00401b7a push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401b7c call call.d [0x4050c0] */
    { u32 _ea = (0x4050c0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b82u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x75 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b82u; }
    }
L_00401b82:
    /* 00401b82 cmp cmp.d [edi + 0x10], 0 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401b86 je je +0x30e */
    if (((u32)cc_a == (u32)cc_b)) goto L_00401e9a;
    /* 00401b8c mov mov.d ecx, [edi + 0xc] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00401b8f test test ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401b91 je je +0xa */
    if (((u32)cc_r == 0)) goto L_00401b9d;
    /* 00401b93 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401b99u;
    { enum { x_sm_ = 0x57, x_fm_ = 0x55 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401b99u; }
    }
    /* 00401b99 mov mov esi, eax */
    r_esi = (r_eax);
    /* 00401b9b jmp jmp +0x2 */
    goto L_00401b9f;
L_00401b9d:
    /* 00401b9d xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
L_00401b9f:
    /* 00401b9f mov mov.d ecx, [edi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00401ba2 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ba8u;
    { enum { x_sm_ = 0x77, x_fm_ = 0x71 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ba8u; }
    }
    /* 00401ba8 add add eax, esi */
    { u32 _a = (r_eax), _b = (r_esi), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401baa mov mov.d [ebp - 0x14], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    MX32(_ea) = (r_eax);
    }
    /* 00401bad add add eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401baf add add eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401bb1 call call +0x21ea */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401bb6u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x50 }; XCALLDK(0x403da0u, xf_00403da0, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401bb6u; }
    /* 00401bb6 mov mov.d ecx, [edi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00401bb9 mov mov ebx, esp */
    r_ebx = (r_esp);
    /* 00401bbb lea lea esi, [edi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    r_esi = (_ea);
    }
    /* 00401bbe mov mov.d [ebp - 0xc], ebx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    MX32(_ea) = (r_ebx);
    }
    /* 00401bc1 call call.d [0x40531c] */
    { u32 _ea = (0x40531cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401bc7u;
    { enum { x_sm_ = 0x2a, x_fm_ = 0x71 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401bc7u; }
    }
    /* 00401bc7 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401bc9 je je +0x2e */
    if (((u32)cc_r == 0)) goto L_00401bf9;
    /* 00401bcb mov mov.d edi, [esi] */
    { u32 _ea = (r_esi);
    r_edi = (M32(_ea));
    }
    /* 00401bcd mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401bcf call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401bd5u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401bd5u; }
    }
    /* 00401bd5 mov mov esi, eax */
    r_esi = (r_eax);
    /* 00401bd7 add add esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00401bd9 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401bdb add add esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00401bdd call call.d [0x40531c] */
    { u32 _ea = (0x40531cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401be3u;
    { enum { x_sm_ = 0x22, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401be3u; }
    }
    /* 00401be3 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401be5 call call.d [0x4052c4] */
    { u32 _ea = (0x4052c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401bebu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x39 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401bebu; }
    }
    /* 00401beb push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401bec push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401bed push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00401bee call call +0x218f */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401bf3u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x10 }; XCALLDK(0x403d82u, xf_00403d82, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401bf3u; }
    /* 00401bf3 mov mov.d edi, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_edi = (MX32(_ea));
    }
    /* 00401bf6 add add esp, 0xc */
    r_esp += 0xcu;
L_00401bf9:
    /* 00401bf9 mov mov.d ecx, [edi + 0xc] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00401bfc test test ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401bfe je je +0x4f */
    if (((u32)cc_r == 0)) goto L_00401c4f;
    /* 00401c00 call call.d [0x40531c] */
    { u32 _ea = (0x40531cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c06u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x51 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c06u; }
    }
    /* 00401c06 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401c08 je je +0x45 */
    if (((u32)cc_r == 0)) goto L_00401c4f;
    /* 00401c0a mov mov.d eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 00401c0d mov mov.d edi, [eax + 0xc] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0xcu;
    r_edi = (MX32(_ea));
    }
    /* 00401c10 mov mov.d ebx, [eax + 0x10] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x10u;
    r_ebx = (MX32(_ea));
    }
    /* 00401c13 add add eax, 0x10 */
    { u32 _a = (r_eax), _b = (0x10u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401c16 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401c18 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c1eu;
    { enum { x_sm_ = 0x4b, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c1eu; }
    }
    /* 00401c1e mov mov esi, eax */
    r_esi = (r_eax);
    /* 00401c20 add add esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00401c22 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401c24 add add esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00401c26 call call.d [0x40531c] */
    { u32 _ea = (0x40531cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c2cu;
    { enum { x_sm_ = 0x22, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c2cu; }
    }
    /* 00401c2c mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401c2e call call.d [0x4052c4] */
    { u32 _ea = (0x4052c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c34u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c34u; }
    }
    /* 00401c34 mov mov ecx, ebx */
    r_ecx = (r_ebx);
    /* 00401c36 mov mov edi, eax */
    r_edi = (r_eax);
    /* 00401c38 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c3eu;
    { enum { x_sm_ = 0x42, x_fm_ = 0x71 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c3eu; }
    }
    /* 00401c3e mov mov.d ecx, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00401c41 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401c42 lea lea eax, [ecx + eax*4] */
    { u32 _ea = (r_ecx + r_eax * 4);
    r_eax = (_ea);
    }
    /* 00401c45 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401c46 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401c47 call call +0x2136 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c4cu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x50 }; XCALLDK(0x403d82u, xf_00403d82, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c4cu; }
    /* 00401c4c add add esp, 0xc */
    r_esp += 0xcu;
L_00401c4f:
    /* 00401c4f mov mov.d edx, [0x40502c] */
    { u32 _ea = (0x40502cu);
    r_edx = (M32(_ea));
    }
    /* 00401c55 mov mov.d eax, [edx] */
    { u32 _ea = (r_edx);
    r_eax = (M32(_ea));
    }
    /* 00401c57 mov mov.d ebx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ebx = (MX32(_ea));
    }
    /* 00401c5a mov mov.d ecx, [ebx + 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00401c5d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401c5e call call.d [0x40537c] */
    { u32 _ea = (0x40537cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c64u;
    { enum { x_sm_ = 0x4f, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c64u; }
    }
    /* 00401c64 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401c66 call call.d [0x405378] */
    { u32 _ea = (0x405378u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c6cu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c6cu; }
    }
    /* 00401c6c mov mov edi, 6 */
    r_edi = (0x6u);
L_00401c71:
    /* 00401c71 mov mov.d esi, [ebx + 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x4u;
    r_esi = (MX32(_ea));
    }
    /* 00401c74 call call -0x989 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c79u;
    { enum { x_sm_ = 0x60, x_fm_ = 0x48 }; XCALLDK(0x4012f0u, xf_004012f0, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c79u; }
    /* 00401c79 sub sub edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      r_edi = (_r);
    }
    /* 00401c7c jne jne -0xd */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401c71;
    /* 00401c7e mov mov eax, ebx */
    r_eax = (r_ebx);
    /* 00401c80 mov mov.d ecx, [eax + 0x10] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00401c83 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401c89u;
    { enum { x_sm_ = 0x43, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401c89u; }
    }
    /* 00401c89 mov mov.d ebx, [0x4052c8] */
    { u32 _ea = (0x4052c8u);
    r_ebx = (M32(_ea));
    }
    /* 00401c8f mov mov esi, eax */
    r_esi = (r_eax);
    /* 00401c91 sub sub esi, 1 */
    { u32 _a = (r_esi), _b = (0x1u), _r = (_a - _b);
      cc_r = _r; 
      r_esi = (_r);
    }
    /* 00401c94 js js +0x19 */
    if (((s32)cc_r < 0)) goto L_00401caf;
L_00401c96:
    /* 00401c96 mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00401c99 mov mov.d edi, [ecx + 0x10] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x10u;
    r_edi = (MX32(_ea));
    }
    /* 00401c9c push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401c9d mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401c9f call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ca5u;
    { enum { x_sm_ = 0x6a, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ca5u; }
    }
    /* 00401ca5 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401ca6 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00401ca8 call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401caau;
    { enum { x_sm_ = 0x2, x_fm_ = 0x38 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401caau; }
    /* 00401caa sub sub esi, 1 */
    { u32 _a = (r_esi), _b = (0x1u), _r = (_a - _b);
      cc_r = _r; 
      r_esi = (_r);
    }
    /* 00401cad jns jns -0x19 */
    if (((s32)cc_r >= 0)) goto L_00401c96;
L_00401caf:
    /* 00401caf mov mov.d esi, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_esi = (MX32(_ea));
    }
    /* 00401cb2 mov mov.d eax, [esi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 00401cb5 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401cb6 lea lea edx, [ebp - 0x18] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    r_edx = (_ea);
    }
    /* 00401cb9 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401cba call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401cc0u;
    { enum { x_sm_ = 0x2d, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401cc0u; }
    }
    /* 00401cc0 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401cc2 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401cc8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x70 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401cc8u; }
    }
    /* 00401cc8 mov mov.d ecx, [esi + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00401ccb test test ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401ccd je je +0x43 */
    if (((u32)cc_r == 0)) goto L_00401d12;
    /* 00401ccf call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401cd5u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401cd5u; }
    }
    /* 00401cd5 mov mov edi, eax */
    r_edi = (r_eax);
    /* 00401cd7 sub sub edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a - _b);
      cc_r = _r; 
      r_edi = (_r);
    }
    /* 00401cda js js +0x1d */
    if (((s32)cc_r < 0)) goto L_00401cf9;
    /* 00401cdc lea lea esp, [esp] */
    { u32 _ea = (r_esp);
    r_esp = (_ea);
    }
L_00401ce0:
    /* 00401ce0 mov mov.d eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 00401ce3 mov mov.d esi, [eax + 0xc] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0xcu;
    r_esi = (MX32(_ea));
    }
    /* 00401ce6 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401ce7 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401ce9 call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401cefu;
    { enum { x_sm_ = 0x63, x_fm_ = 0x29 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401cefu; }
    }
    /* 00401cef push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401cf0 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401cf2 call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401cf4u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x50 }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401cf4u; }
    /* 00401cf4 sub sub edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a - _b);
      cc_r = _r; 
      r_edi = (_r);
    }
    /* 00401cf7 jns jns -0x19 */
    if (((s32)cc_r >= 0)) goto L_00401ce0;
L_00401cf9:
    /* 00401cf9 mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00401cfc mov mov.d eax, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 00401cff push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401d00 lea lea edx, [ebp - 0x18] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    r_edx = (_ea);
    }
    /* 00401d03 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00401d04 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d0au;
    { enum { x_sm_ = 0x47, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d0au; }
    }
    /* 00401d0a mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401d0c call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d12u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x52 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d12u; }
    }
L_00401d12:
    /* 00401d12 mov mov.d ebx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ebx = (MX32(_ea));
    }
    /* 00401d15 mov mov.d [ebp - 0x18], 6 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    MX32(_ea) = (0x6u);
    }
    /* 00401d1c xor xor edi, edi */
    { u32 _a = (r_edi), _b = (r_edi), _r = (_a ^ _b);
      r_edi = (_r);
    }
    /* 00401d1e mov mov edi, edi */
    r_edi = (r_edi);
L_00401d20:
    /* 00401d20 cmp cmp.d [0x40a02c], edi */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401d26 mov mov.d esi, [ebx + 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x4u;
    r_esi = (MX32(_ea));
    }
    /* 00401d29 jne jne +0x5b */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401d86;
    /* 00401d2b mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401d2d call call.d [0x405370] */
    { u32 _ea = (0x405370u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d33u;
    { enum { x_sm_ = 0x6a, x_fm_ = 0x61 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d33u; }
    }
    /* 00401d33 cmp cmp.d [0x40a024], edi */
    { u32 _ea = (0x40a024u);
    { u32 _a = (M32(_ea)), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401d39 mov mov.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (0x1u);
    }
    /* 00401d43 jne jne +0x33 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401d78;
    /* 00401d45 mov mov.d [0x40a024], esi */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_esi);
    }
    /* 00401d4b call call.d [0x405144] */
    { u32 _ea = (0x405144u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d51u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d51u; }
    }
    /* 00401d51 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401d53 call call.d [0x405148] */
    { u32 _ea = (0x405148u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d59u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d59u; }
    }
    /* 00401d59 mov mov.d eax, [0x405034] */
    { u32 _ea = (0x405034u);
    r_eax = (M32(_ea));
    }
    /* 00401d5e cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401d61 jne jne +0xf */
    if (((u8)cc_a != (u8)cc_b)) goto L_00401d72;
    /* 00401d63 call call.d [0x4053b0] */
    { u32 _ea = (0x4053b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d69u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d69u; }
    }
    /* 00401d69 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00401d6b mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401d6d mov mov.d eax, [edx + 0x60] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 00401d70 call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d72u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x41 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d72u; }
L_00401d72:
    /* 00401d72 mov mov.d [0x40a024], edi */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_edi);
    }
L_00401d78:
    /* 00401d78 call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d7eu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d7eu; }
    }
    /* 00401d7e mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401d80 call call.d [0x405230] */
    { u32 _ea = (0x405230u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d86u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x7a }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d86u; }
    }
L_00401d86:
    /* 00401d86 cmp cmp.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401d8d jne jne +0x75 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401e04;
    /* 00401d8f call call.d [0x405024] */
    { u32 _ea = (0x405024u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401d95u;
    { enum { x_sm_ = 0x6a, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401d95u; }
    }
    /* 00401d95 mov mov.d ecx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_ecx = (M32(_ea));
    }
    /* 00401d9b cmp cmp.b [ecx], 0 */
    { u32 _ea = (r_ecx);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401d9e jne jne +0x8 */
    if (((u8)cc_a != (u8)cc_b)) goto L_00401da8;
    /* 00401da0 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401da2 call call.d [0x405374] */
    { u32 _ea = (0x405374u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401da8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x2 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401da8u; }
    }
L_00401da8:
    /* 00401da8 call call.d [0x40503c] */
    { u32 _ea = (0x40503cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401daeu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401daeu; }
    }
    /* 00401dae call call.d [0x405030] */
    { u32 _ea = (0x405030u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401db4u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x64 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401db4u; }
    }
    /* 00401db4 cmp cmp.d [0x40a024], edi */
    { u32 _ea = (0x40a024u);
    { u32 _a = (M32(_ea)), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401dba mov mov.d [0x40a02c], edi */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (r_edi);
    }
    /* 00401dc0 jne jne +0x34 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401df6;
    /* 00401dc2 mov mov.d [0x40a024], esi */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_esi);
    }
    /* 00401dc8 call call.d [0x405144] */
    { u32 _ea = (0x405144u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401dceu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401dceu; }
    }
    /* 00401dce mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401dd0 call call.d [0x405148] */
    { u32 _ea = (0x405148u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401dd6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401dd6u; }
    }
    /* 00401dd6 mov mov.d edx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_edx = (M32(_ea));
    }
    /* 00401ddc cmp cmp.b [edx], 0 */
    { u32 _ea = (r_edx);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401ddf jne jne +0xf */
    if (((u8)cc_a != (u8)cc_b)) goto L_00401df0;
    /* 00401de1 call call.d [0x4053b0] */
    { u32 _ea = (0x4053b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401de7u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401de7u; }
    }
    /* 00401de7 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00401de9 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401deb mov mov.d eax, [edx + 0x60] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 00401dee call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401df0u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x44 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401df0u; }
L_00401df0:
    /* 00401df0 mov mov.d [0x40a024], edi */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_edi);
    }
L_00401df6:
    /* 00401df6 call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401dfcu;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401dfcu; }
    }
    /* 00401dfc mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401dfe call call.d [0x405230] */
    { u32 _ea = (0x405230u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e04u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x5a }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e04u; }
    }
L_00401e04:
    /* 00401e04 sub sub.d [ebp - 0x18], 1 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    { u32 _a = (MX32(_ea)), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      MX32(_ea) = (_r);
    }
    }
    /* 00401e08 jne jne -0xee */
    if (((u32)cc_a != (u32)cc_b)) goto L_00401d20;
    /* 00401e0e cmp cmp.d [ebp - 0x14], edi */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    { u32 _a = (MX32(_ea)), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401e11 jle jle +0x6d */
    if (((s32)cc_a <= (s32)cc_b)) goto L_00401e80;
    /* 00401e13 mov mov.d ebx, [0x4050c8] */
    { u32 _ea = (0x4050c8u);
    r_ebx = (M32(_ea));
    }
    /* 00401e19 lea lea esp, [esp] */
    { u32 _ea = (r_esp);
    r_esp = (_ea);
    }
L_00401e20:
    /* 00401e20 mov mov.d ecx, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00401e23 mov mov.d esi, [ecx + edi*4] */
    { u32 _ea = (r_ecx + r_edi * 4);
    r_esi = (M32(_ea));
    }
    /* 00401e26 test test esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401e28 je je +0x49 */
    if (((u32)cc_r == 0)) goto L_00401e73;
    /* 00401e2a test test.d [esi + 0x4], 0x7ffff */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    { u32 _a = (MX32(_ea)), _b = (0x7ffffu), _r = (_a & _b);
      cc_r = _r; 
    }
    }
    /* 00401e31 je je +0x40 */
    if (((u32)cc_r == 0)) goto L_00401e73;
    /* 00401e33 mov mov.d edx, [0x4052cc] */
    { u32 _ea = (0x4052ccu);
    r_edx = (M32(_ea));
    }
    /* 00401e39 mov mov.d eax, [edx] */
    { u32 _ea = (r_edx);
    r_eax = (M32(_ea));
    }
    /* 00401e3b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401e3c mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401e3e call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e44u;
    { enum { x_sm_ = 0x6f, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e44u; }
    }
    /* 00401e44 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401e46 je je +0xa */
    if (((u8)cc_r == 0)) goto L_00401e52;
    /* 00401e48 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401e4a call call.d [0x4052d0] */
    { u32 _ea = (0x4052d0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e50u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e50u; }
    }
    /* 00401e50 jmp jmp +0x2 */
    goto L_00401e54;
L_00401e52:
    /* 00401e52 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
L_00401e54:
    /* 00401e54 mov mov.d ecx, [esi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00401e57 and and ecx, 0x7ffff */
    { u32 _a = (r_ecx), _b = (0x7ffffu), _r = (_a & _b);
      r_ecx = (_r);
    }
    /* 00401e5d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401e5e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401e5f mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00401e61 call call.d [0x4052d4] */
    { u32 _ea = (0x4052d4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e67u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x29 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e67u; }
    }
    /* 00401e67 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401e68 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401e69 push push 0x40574c */
    r_esp -= 4; MX32(r_esp) = (0x40574cu);
    /* 00401e6e call call ebx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e70u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x5a }; XCALL(r_ebx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e70u; }
    /* 00401e70 add add esp, 0x14 */
    r_esp += 0x14u;
L_00401e73:
    /* 00401e73 add add edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 00401e76 cmp cmp.d edi, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    { u32 _a = (r_edi), _b = (MX32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401e79 jl jl -0x5b */
    if (((s32)cc_a < (s32)cc_b)) goto L_00401e20;
    /* 00401e7b mov mov.d ebx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ebx = (MX32(_ea));
    }
    /* 00401e7e xor xor edi, edi */
    { u32 _a = (r_edi), _b = (r_edi), _r = (_a ^ _b);
      r_edi = (_r);
    }
L_00401e80:
    /* 00401e80 mov mov.d esi, [0x40523c] */
    { u32 _ea = (0x40523cu);
    r_esi = (M32(_ea));
    }
    /* 00401e86 lea lea eax, [ebx + 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0x10u;
    r_eax = (_ea);
    }
    /* 00401e89 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401e8a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401e8b call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e8du;
    { enum { x_sm_ = 0x6b, x_fm_ = 0x68 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e8du; }
    /* 00401e8d lea lea eax, [ebx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebx) + 0xcu;
    r_eax = (_ea);
    }
    /* 00401e90 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00401e91 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401e92 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401e94u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x15 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401e94u; }
    /* 00401e94 mov mov.d edi, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_edi = (MX32(_ea));
    }
    /* 00401e97 add add esp, 0x10 */
    r_esp += 0x10u;
L_00401e9a:
    /* 00401e9a mov mov.d ecx, [edi + 0x18] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x18u;
    r_ecx = (MX32(_ea));
    }
    /* 00401e9d test test ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401e9f lea lea esi, [edi + 0x18] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x18u;
    r_esi = (_ea);
    }
    /* 00401ea2 je je +0x39 */
    if (((u32)cc_r == 0)) goto L_00401edd;
    /* 00401ea4 mov mov.d eax, [edi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 00401ea7 mov mov.d [0x40a024], eax */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_eax);
    }
    /* 00401eac call call.d [0x405318] */
    { u32 _ea = (0x405318u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401eb2u;
    { enum { x_sm_ = 0x77, x_fm_ = 0x30 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401eb2u; }
    }
    /* 00401eb2 mov mov.d eax, [esi] */
    { u32 _ea = (r_esi);
    r_eax = (M32(_ea));
    }
    /* 00401eb4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401eb5 lea lea ecx, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_ecx = (_ea);
    }
    /* 00401eb8 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00401eb9 mov mov.d [0x40a024], 0 */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (0x0u);
    }
    /* 00401ec3 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ec9u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ec9u; }
    }
    /* 00401ec9 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401ecb call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ed1u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ed1u; }
    }
    /* 00401ed1 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00401ed3 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00401ed4 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401edau;
    { enum { x_sm_ = 0x0, x_fm_ = 0x77 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401edau; }
    }
    /* 00401eda add add esp, 8 */
    r_esp += 0x8u;
L_00401edd:
    /* 00401edd call call -0xe82 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401ee2u;
    { enum { x_sm_ = 0x77, x_fm_ = 0x55 }; XCALLDK(0x401060u, xf_00401060, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401ee2u; }
    /* 00401ee2 cmp cmp.d [edi + 0x8], 0 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00401ee6 je je +0x322 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040220e;
    /* 00401eec mov mov.d edx, [0x405014] */
    { u32 _ea = (0x405014u);
    r_edx = (M32(_ea));
    }
    /* 00401ef2 mov mov.d eax, [edx] */
    { u32 _ea = (r_edx);
    r_eax = (M32(_ea));
    }
    /* 00401ef4 mov mov.d ecx, [edi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00401ef7 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401ef8 call call.d [0x40537c] */
    { u32 _ea = (0x40537cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401efeu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401efeu; }
    }
    /* 00401efe mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00401f00 call call.d [0x405378] */
    { u32 _ea = (0x405378u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401f06u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401f06u; }
    }
    /* 00401f06 lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 00401f09 push push 3 */
    r_esp -= 4; MX32(r_esp) = (0x3u);
    /* 00401f0b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00401f0c mov mov esi, 6 */
    r_esi = (0x6u);
    /* 00401f11 call call.d [0x405008] */
    { u32 _ea = (0x405008u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x401f17u;
    { enum { x_sm_ = 0x21, x_fm_ = 0x7c }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x401f17u; }
    }
    /* 00401f17 add add esp, 8 */
    r_esp += 0x8u;
    /* 00401f1a mov mov ecx, 0x40577c */
    r_ecx = (0x40577cu);
    /* 00401f1f lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
L_00401f22:
    /* 00401f22 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00401f25 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401f28 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401f48;
    /* 00401f2a test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f2d je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00401f44;
    /* 00401f2f mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00401f33 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401f37 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401f48;
    /* 00401f39 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401f3c add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00401f3f test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f42 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00401f22;
L_00401f44:
    /* 00401f44 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401f46 jmp jmp +0x5 */
    goto L_00401f4d;
L_00401f48:
    /* 00401f48 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00401f4a sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_00401f4d:
    /* 00401f4d test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f4f jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00401f59;
    /* 00401f51 lea lea esi, [eax + 0x5] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x5u;
    r_esi = (_ea);
    }
    /* 00401f54 jmp jmp +0x1fb */
    goto L_00402154;
L_00401f59:
    /* 00401f59 mov mov ecx, 0x405784 */
    r_ecx = (0x405784u);
    /* 00401f5e lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
L_00401f61:
    /* 00401f61 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00401f64 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401f67 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401f87;
    /* 00401f69 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f6c je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00401f83;
    /* 00401f6e mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00401f72 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401f76 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401f87;
    /* 00401f78 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401f7b add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00401f7e test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f81 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00401f61;
L_00401f83:
    /* 00401f83 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401f85 jmp jmp +0x5 */
    goto L_00401f8c;
L_00401f87:
    /* 00401f87 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00401f89 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_00401f8c:
    /* 00401f8c test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401f8e jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00401f98;
    /* 00401f90 lea lea esi, [eax + 0x8] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x8u;
    r_esi = (_ea);
    }
    /* 00401f93 jmp jmp +0x1bc */
    goto L_00402154;
L_00401f98:
    /* 00401f98 mov mov ecx, 0x40578c */
    r_ecx = (0x40578cu);
    /* 00401f9d lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
L_00401fa0:
    /* 00401fa0 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00401fa3 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401fa6 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401fc6;
    /* 00401fa8 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401fab je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00401fc2;
    /* 00401fad mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00401fb1 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401fb5 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00401fc6;
    /* 00401fb7 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401fba add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00401fbd test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401fc0 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00401fa0;
L_00401fc2:
    /* 00401fc2 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00401fc4 jmp jmp +0x5 */
    goto L_00401fcb;
L_00401fc6:
    /* 00401fc6 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00401fc8 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_00401fcb:
    /* 00401fcb test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401fcd jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00401fd7;
    /* 00401fcf lea lea esi, [eax + 0x9] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x9u;
    r_esi = (_ea);
    }
    /* 00401fd2 jmp jmp +0x17d */
    goto L_00402154;
L_00401fd7:
    /* 00401fd7 mov mov ecx, 0x405794 */
    r_ecx = (0x405794u);
    /* 00401fdc lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 00401fdf nop nop */
L_00401fe0:
    /* 00401fe0 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00401fe3 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401fe6 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402006;
    /* 00401fe8 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00401feb je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00402002;
    /* 00401fed mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00401ff1 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00401ff5 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402006;
    /* 00401ff7 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00401ffa add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00401ffd test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402000 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00401fe0;
L_00402002:
    /* 00402002 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402004 jmp jmp +0x5 */
    goto L_0040200b;
L_00402006:
    /* 00402006 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00402008 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_0040200b:
    /* 0040200b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040200d jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00402017;
    /* 0040200f lea lea esi, [eax + 0xe] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0xeu;
    r_esi = (_ea);
    }
    /* 00402012 jmp jmp +0x13d */
    goto L_00402154;
L_00402017:
    /* 00402017 mov mov ecx, 0x40579c */
    r_ecx = (0x40579cu);
    /* 0040201c lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 0040201f nop nop */
L_00402020:
    /* 00402020 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00402023 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402026 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402046;
    /* 00402028 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040202b je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00402042;
    /* 0040202d mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00402031 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402035 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402046;
    /* 00402037 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 0040203a add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0040203d test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402040 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00402020;
L_00402042:
    /* 00402042 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402044 jmp jmp +0x5 */
    goto L_0040204b;
L_00402046:
    /* 00402046 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00402048 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_0040204b:
    /* 0040204b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040204d jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00402057;
    /* 0040204f lea lea esi, [eax + 0x15] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x15u;
    r_esi = (_ea);
    }
    /* 00402052 jmp jmp +0xfd */
    goto L_00402154;
L_00402057:
    /* 00402057 mov mov ecx, 0x4057a4 */
    r_ecx = (0x4057a4u);
    /* 0040205c lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 0040205f nop nop */
L_00402060:
    /* 00402060 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00402063 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402066 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402086;
    /* 00402068 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040206b je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00402082;
    /* 0040206d mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00402071 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402075 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402086;
    /* 00402077 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 0040207a add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0040207d test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402080 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00402060;
L_00402082:
    /* 00402082 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402084 jmp jmp +0x5 */
    goto L_0040208b;
L_00402086:
    /* 00402086 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00402088 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_0040208b:
    /* 0040208b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040208d jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00402097;
    /* 0040208f lea lea esi, [eax + 0x16] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x16u;
    r_esi = (_ea);
    }
    /* 00402092 jmp jmp +0xbd */
    goto L_00402154;
L_00402097:
    /* 00402097 mov mov ecx, 0x4057ac */
    r_ecx = (0x4057acu);
    /* 0040209c lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 0040209f nop nop */
L_004020a0:
    /* 004020a0 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 004020a3 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 004020a6 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_004020c6;
    /* 004020a8 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004020ab je je +0x15 */
    if (((u16)cc_r == 0)) goto L_004020c2;
    /* 004020ad mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 004020b1 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 004020b5 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_004020c6;
    /* 004020b7 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 004020ba add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004020bd test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004020c0 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_004020a0;
L_004020c2:
    /* 004020c2 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004020c4 jmp jmp +0x5 */
    goto L_004020cb;
L_004020c6:
    /* 004020c6 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 004020c8 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_004020cb:
    /* 004020cb test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004020cd jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_004020d7;
    /* 004020cf lea lea esi, [eax + 0x12] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x12u;
    r_esi = (_ea);
    }
    /* 004020d2 jmp jmp +0x7d */
    goto L_00402154;
L_004020d7:
    /* 004020d7 mov mov ecx, 0x4057b4 */
    r_ecx = (0x4057b4u);
    /* 004020dc lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 004020df nop nop */
L_004020e0:
    /* 004020e0 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 004020e3 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 004020e6 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402106;
    /* 004020e8 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004020eb je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00402102;
    /* 004020ed mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 004020f1 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 004020f5 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402106;
    /* 004020f7 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 004020fa add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004020fd test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402100 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_004020e0;
L_00402102:
    /* 00402102 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402104 jmp jmp +0x5 */
    goto L_0040210b;
L_00402106:
    /* 00402106 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00402108 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_0040210b:
    /* 0040210b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040210d jne jne +0x5 */
    if (((u32)cc_r != 0)) goto L_00402114;
    /* 0040210f lea lea esi, [eax + 0x3] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3u;
    r_esi = (_ea);
    }
    /* 00402112 jmp jmp +0x40 */
    goto L_00402154;
L_00402114:
    /* 00402114 mov mov ecx, 0x4057bc */
    r_ecx = (0x4057bcu);
    /* 00402119 lea lea eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (_ea);
    }
    /* 0040211c lea lea esp, [esp] */
    { u32 _ea = (r_esp);
    r_esp = (_ea);
    }
L_00402120:
    /* 00402120 mov mov.w dx, [eax] */
    { u32 _ea = (r_eax);
    SET16(r_edx, M16(_ea));
    }
    /* 00402123 cmp cmp.w dx, [ecx] */
    { u32 _ea = (r_ecx);
    { u32 _a = ((r_edx & 0xffffu)), _b = (M16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402126 jne jne +0x1e */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402146;
    /* 00402128 test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040212b je je +0x15 */
    if (((u16)cc_r == 0)) goto L_00402142;
    /* 0040212d mov mov.w dx, [eax + 0x2] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x2u;
    SET16(r_edx, MX16(_ea));
    }
    /* 00402131 cmp cmp.w dx, [ecx + 0x2] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x2u;
    { u32 _a = ((r_edx & 0xffffu)), _b = (MX16(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      cf = xcf_sub(2, _a, _b);
      (void)_r;
    }
    }
    /* 00402135 jne jne +0xf */
    if (((u16)cc_a != (u16)cc_b)) goto L_00402146;
    /* 00402137 add add eax, 4 */
    { u32 _a = (r_eax), _b = (0x4u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 0040213a add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 0040213d test test dx, dx */
    { u32 _a = ((r_edx & 0xffffu)), _b = ((r_edx & 0xffffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402140 jne jne -0x22 */
    if (((u16)cc_r != 0)) goto L_00402120;
L_00402142:
    /* 00402142 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402144 jmp jmp +0x5 */
    goto L_0040214b;
L_00402146:
    /* 00402146 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      cf = xcf_sbb(4, _a, _b, cf);
      r_eax = (_r);
    }
    /* 00402148 sbb sbb eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b - cf);
      r_eax = (_r);
    }
L_0040214b:
    /* 0040214b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040214d jne jne +0x5 */
    if (((u32)cc_r != 0)) goto L_00402154;
    /* 0040214f mov mov esi, 0x14 */
    r_esi = (0x14u);
L_00402154:
    /* 00402154 cmp cmp.d [ebp + 0x8], 1 */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x8u;
    { u32 _a = (MX32(_ea)), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402158 mov mov.d ecx, [0x405014] */
    { u32 _ea = (0x405014u);
    r_ecx = (M32(_ea));
    }
    /* 0040215e mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 00402160 mov mov.d [edx + 0x10], esi */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x10u;
    MX32(_ea) = (r_esi);
    }
    /* 00402163 mov mov.d eax, [0x405014] */
    { u32 _ea = (0x405014u);
    r_eax = (M32(_ea));
    }
    /* 00402168 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 0040216a mov mov.d edx, [ecx + 0x10] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x10u;
    r_edx = (MX32(_ea));
    }
    /* 0040216d mov mov.d [edi + 0x30], edx */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x30u;
    MX32(_ea) = (r_edx);
    }
    /* 00402170 jne jne +0x1d */
    if (((u32)cc_a != (u32)cc_b)) goto L_0040218f;
    /* 00402172 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00402173 call call -0xb88 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402178u;
    { enum { x_sm_ = 0x27, x_fm_ = 0x15 }; XCALLDK(0x4015f0u, xf_004015f0, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402178u; }
    /* 00402178 add add esp, 4 */
    r_esp += 0x4u;
    /* 0040217b lea lea esp, [ebp - 0x24] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    r_esp = (_ea);
    }
    /* 0040217e pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0040217f pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00402180 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00402181 mov mov.d ecx, [ebp - 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00402184 xor xor ecx, ebp */
    { u32 _a = (r_ecx), _b = (r_ebp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00402186 call call +0x1bfd */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x40218bu;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x40218bu; }
    /* 0040218b mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 0040218d pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 0040218e ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
L_0040218f:
    /* 0040218f call call.d [0x4052e8] */
    { u32 _ea = (0x4052e8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402195u;
    { enum { x_sm_ = 0x7f, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402195u; }
    }
    /* 00402195 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402197 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402198 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40219eu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40219eu; }
    }
    /* 0040219e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040219f lea lea ecx, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_ecx = (_ea);
    }
    /* 004021a2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004021a3 call call.d [0x4052d8] */
    { u32 _ea = (0x4052d8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021a9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021a9u; }
    }
    /* 004021a9 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004021ab push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004021ac lea lea esi, [edi + 0x20] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x20u;
    r_esi = (_ea);
    }
    /* 004021af call call.d [0x40525c] */
    { u32 _ea = (0x40525cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021b5u;
    { enum { x_sm_ = 0x24, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021b5u; }
    }
    /* 004021b5 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004021b6 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004021b7 call call.d [0x405250] */
    { u32 _ea = (0x405250u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021bdu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x30 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021bdu; }
    }
    /* 004021bd mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 004021bf add add esp, 0x18 */
    r_esp += 0x18u;
    /* 004021c2 push push 0x4015f0 */
    r_esp -= 4; MX32(r_esp) = (0x4015f0u);
    /* 004021c7 lea lea eax, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_eax = (_ea);
    }
    /* 004021ca push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004021cb call call.d [0x4052dc] */
    { u32 _ea = (0x4052dcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021d1u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x70 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021d1u; }
    }
    /* 004021d1 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004021d2 lea lea ecx, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_ecx = (_ea);
    }
    /* 004021d5 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004021d6 mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 004021d8 call call.d [0x4052e0] */
    { u32 _ea = (0x4052e0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021deu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x30 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021deu; }
    }
    /* 004021de mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 004021e0 push push 0x10000 */
    r_esp -= 4; MX32(r_esp) = (0x10000u);
    /* 004021e5 lea lea edx, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_edx = (_ea);
    }
    /* 004021e8 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004021e9 call call.d [0x4052e4] */
    { u32 _ea = (0x4052e4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4021efu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x30 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4021efu; }
    }
    /* 004021ef mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 004021f1 mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 004021f3 mov mov.d eax, [eax + 0x88] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x88u;
    r_eax = (MX32(_ea));
    }
    /* 004021f9 push push 4 */
    r_esp -= 4; MX32(r_esp) = (0x4u);
    /* 004021fb lea lea edx, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_edx = (_ea);
    }
    /* 004021fe push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004021ff call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402201u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x30 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402201u; }
    /* 00402201 mov mov.d ecx, [esi] */
    { u32 _ea = (r_esi);
    r_ecx = (M32(_ea));
    }
    /* 00402203 mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 00402205 mov mov.d edx, [edx + 0x64] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x64u;
    r_edx = (MX32(_ea));
    }
    /* 00402208 lea lea eax, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_eax = (_ea);
    }
    /* 0040220b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040220c call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40220eu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x15 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40220eu; }
L_0040220e:
    /* 0040220e lea lea esp, [ebp - 0x24] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    r_esp = (_ea);
    }
    /* 00402211 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00402212 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00402213 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00402214 mov mov.d ecx, [ebp - 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00402217 xor xor ecx, ebp */
    { u32 _a = (r_ecx), _b = (r_ebp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00402219 call call +0x1b6a */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x40221eu;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x40221eu; }
    /* 0040221e mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 00402220 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 00402221 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00402230 ---- */
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00401b10(XCtx *c);
void XRC_CC xf_00401400(XCtx *c);
void XRC_CC xf_00401400(XCtx *c);
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00401b10(XCtx *c);
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00401b10(XCtx *c);
u32 XRC_CC xd_00401b10(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00401b10(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00402230(XCtx *c);
XRC_THUNK(00402230)
void XRC_CC xf_00402230(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    double f0 = 0;
    u32 x_fsw = 0, x_fcw = 0x27f;
    XRC_LOCALS
    XRC_FCW_INIT
    XRC_PROLOGUE
    XRC_FN_ENTER(0x402230u)
    /* 00402230 sub sub esp, 0x7b0 */
    r_esp -= 0x7b0u;
    /* 00402236 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 0040223b xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040223d mov mov.d [esp + 0x7ac], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7acu;
    MX32(_ea) = (r_eax);
    }
    /* 00402244 mov mov.d ecx, [0x405188] */
    { u32 _ea = (0x405188u);
    r_ecx = (M32(_ea));
    }
    /* 0040224a mov mov.d [ecx], 0x200000 */
    { u32 _ea = (r_ecx);
    M32(_ea) = (0x200000u);
    }
    /* 00402250 mov mov.d edx, [0x405184] */
    { u32 _ea = (0x405184u);
    r_edx = (M32(_ea));
    }
    /* 00402256 mov mov.d [edx], 0x200000 */
    { u32 _ea = (r_edx);
    M32(_ea) = (0x200000u);
    }
    /* 0040225c mov mov.d eax, [esp + 0x7b8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7b8u;
    r_eax = (MX32(_ea));
    }
    /* 00402263 mov mov.d [esp + 0x8], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    MX32(_ea) = (r_eax);
    }
    /* 00402267 mov mov.d eax, [0x405180] */
    { u32 _ea = (0x405180u);
    r_eax = (M32(_ea));
    }
    /* 0040226c mov mov.d [eax], 0x401230 */
    { u32 _ea = (r_eax);
    M32(_ea) = (0x401230u);
    }
    /* 00402272 mov mov.d ecx, [0x40517c] */
    { u32 _ea = (0x40517cu);
    r_ecx = (M32(_ea));
    }
    /* 00402278 mov mov.d [ecx], 0x401360 */
    { u32 _ea = (r_ecx);
    M32(_ea) = (0x401360u);
    }
    /* 0040227e mov mov.d edx, [0x405178] */
    { u32 _ea = (0x405178u);
    r_edx = (M32(_ea));
    }
    /* 00402284 mov mov.d [edx], 0x20000000 */
    { u32 _ea = (r_edx);
    M32(_ea) = (0x20000000u);
    }
    /* 0040228a push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040228b xor xor ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 0040228d push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 0040228e mov mov eax, 1 */
    r_eax = (0x1u);
    /* 00402293 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00402294 or or esi, -1 */
    { u32 _a = (r_esi), _b = (0xffffffffu), _r = (_a | _b);
      r_esi = (_r);
    }
    /* 00402297 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00402298 mov mov.d [esp + 0x1dc], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1dcu;
    MX32(_ea) = (r_ebx);
    }
    /* 0040229f mov mov.d [esp + 0x1e0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1e0u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022a6 mov mov.d [esp + 0x1e8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1e8u;
    MX32(_ea) = (r_esi);
    }
    /* 004022ad mov mov.d [esp + 0x1f0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1f0u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022b4 mov mov.d [esp + 0x1f4], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1f4u;
    MX32(_ea) = (r_eax);
    }
    /* 004022bb mov mov.d [esp + 0x1f8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1f8u;
    MX32(_ea) = (r_esi);
    }
    /* 004022c2 mov mov.d [esp + 0x1fc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1fcu;
    MX32(_ea) = (r_esi);
    }
    /* 004022c9 mov mov.d [esp + 0x200], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x200u;
    MX32(_ea) = (r_esi);
    }
    /* 004022d0 mov mov.d [esp + 0x204], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x204u;
    MX32(_ea) = (r_esi);
    }
    /* 004022d7 mov mov.d [esp + 0x208], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x208u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022de mov mov.d [esp + 0x20c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20cu;
    MX32(_ea) = (r_ebx);
    }
    /* 004022e5 mov mov.d [esp + 0x210], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x210u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022ec mov mov.d [esp + 0x214], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x214u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022f3 mov mov.d [esp + 0x218], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x218u;
    MX32(_ea) = (r_ebx);
    }
    /* 004022fa mov mov.d [esp + 0x21c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x21cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402301 mov mov.d [esp + 0x220], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x220u;
    MX32(_ea) = (r_esi);
    }
    /* 00402308 mov mov.d [esp + 0x224], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x224u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040230f mov mov.d [esp + 0x228], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x228u;
    MX32(_ea) = (r_eax);
    }
    /* 00402316 mov mov.d [esp + 0x22c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x22cu;
    MX32(_ea) = (r_esi);
    }
    /* 0040231d mov mov.d [esp + 0x230], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x230u;
    MX32(_ea) = (r_esi);
    }
    /* 00402324 mov mov.d [esp + 0x234], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x234u;
    MX32(_ea) = (r_esi);
    }
    /* 0040232b mov mov.d [esp + 0x238], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x238u;
    MX32(_ea) = (r_esi);
    }
    /* 00402332 mov mov.d [esp + 0x23c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x23cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402339 mov mov.d [esp + 0x240], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x240u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402340 mov mov.d [esp + 0x244], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x244u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402347 mov mov.d [esp + 0x248], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x248u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040234e mov mov.d [esp + 0x24c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402355 mov mov.d [esp + 0x250], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x250u;
    MX32(_ea) = (r_esi);
    }
    /* 0040235c mov mov.d [esp + 0x254], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x254u;
    MX32(_ea) = (r_esi);
    }
    /* 00402363 mov mov.d [esp + 0x258], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x258u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040236a mov mov.d [esp + 0x25c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x25cu;
    MX32(_ea) = (r_eax);
    }
    /* 00402371 mov mov.d [esp + 0x260], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x260u;
    MX32(_ea) = (r_esi);
    }
    /* 00402378 mov mov.d [esp + 0x264], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x264u;
    MX32(_ea) = (r_esi);
    }
    /* 0040237f mov mov.d [esp + 0x268], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x268u;
    MX32(_ea) = (r_esi);
    }
    /* 00402386 mov mov.d [esp + 0x26c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x26cu;
    MX32(_ea) = (r_esi);
    }
    /* 0040238d mov mov.d [esp + 0x270], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x270u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402394 mov mov.d [esp + 0x274], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x274u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040239b mov mov.d [esp + 0x278], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x278u;
    MX32(_ea) = (r_ebx);
    }
    /* 004023a2 mov mov.d [esp + 0x27c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x27cu;
    MX32(_ea) = (r_ebx);
    }
    /* 004023a9 mov mov.d [esp + 0x280], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x280u;
    MX32(_ea) = (r_ebx);
    }
    /* 004023b0 mov mov.d [esp + 0x284], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x284u;
    MX32(_ea) = (r_esi);
    }
    /* 004023b7 mov mov.d [esp + 0x288], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x288u;
    MX32(_ea) = (r_esi);
    }
    /* 004023be mov mov.d [esp + 0x28c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28cu;
    MX32(_ea) = (r_ebx);
    }
    /* 004023c5 mov mov.d [esp + 0x290], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x290u;
    MX32(_ea) = (r_eax);
    }
    /* 004023cc mov mov.d [esp + 0x294], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x294u;
    MX32(_ea) = (r_esi);
    }
    /* 004023d3 mov mov.d [esp + 0x298], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x298u;
    MX32(_ea) = (r_esi);
    }
    /* 004023da mov mov.d [esp + 0x29c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x29cu;
    MX32(_ea) = (r_esi);
    }
    /* 004023e1 mov mov.d [esp + 0x2a0], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2a0u;
    MX32(_ea) = (r_esi);
    }
    /* 004023e8 mov mov.d [esp + 0x2a4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2a4u;
    MX32(_ea) = (r_ebx);
    }
    /* 004023ef mov mov.d [esp + 0x2a8], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2a8u;
    MX32(_ea) = (r_ebx);
    }
    /* 004023f6 mov mov.d [esp + 0x2ac], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2acu;
    MX32(_ea) = (r_ebx);
    }
    /* 004023fd mov mov.d [esp + 0x2b0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2b0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402404 mov mov.d [esp + 0x2b4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2b4u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040240b mov mov.d [esp + 0x2b8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2b8u;
    MX32(_ea) = (r_esi);
    }
    /* 00402412 mov mov.d [esp + 0x2bc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2bcu;
    MX32(_ea) = (r_esi);
    }
    /* 00402419 mov mov.d [esp + 0x2c0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2c0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402420 mov mov.d [esp + 0x2c4], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2c4u;
    MX32(_ea) = (r_eax);
    }
    /* 00402427 mov mov.d [esp + 0x2c8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2c8u;
    MX32(_ea) = (r_esi);
    }
    /* 0040242e mov mov.d [esp + 0x2cc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2ccu;
    MX32(_ea) = (r_esi);
    }
    /* 00402435 mov mov.d [esp + 0x2d0], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2d0u;
    MX32(_ea) = (r_esi);
    }
    /* 0040243c mov mov.d [esp + 0x2d4], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2d4u;
    MX32(_ea) = (r_esi);
    }
    /* 00402443 mov mov.d [esp + 0x2d8], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2d8u;
    MX32(_ea) = (r_ebx);
    }
    /* 0040244a mov mov.d ecx, [0x405174] */
    { u32 _ea = (0x405174u);
    r_ecx = (M32(_ea));
    }
    /* 00402450 mov mov.d edx, [0x405170] */
    { u32 _ea = (0x405170u);
    r_edx = (M32(_ea));
    }
    /* 00402456 mov mov.d [esp + 0x2f8], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2f8u;
    MX32(_ea) = (r_eax);
    }
    /* 0040245d mov mov.d [esp + 0x1ec], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1ecu;
    MX32(_ea) = (r_eax);
    }
    /* 00402464 mov mov.d [esp + 0x2dc], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2dcu;
    MX32(_ea) = (r_ebx);
    }
    /* 0040246b mov mov.d [esp + 0x2e0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2e0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402472 mov mov.d [esp + 0x2e4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2e4u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402479 mov mov.d [esp + 0x2e8], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2e8u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402480 mov mov.d [esp + 0x2ec], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2ecu;
    MX32(_ea) = (r_esi);
    }
    /* 00402487 mov mov.d [esp + 0x2f0], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2f0u;
    MX32(_ea) = (r_esi);
    }
    /* 0040248e mov mov.d [esp + 0x2f4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2f4u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402495 mov mov.d [esp + 0x2fc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2fcu;
    MX32(_ea) = (r_esi);
    }
    /* 0040249c mov mov.d [esp + 0x300], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x300u;
    MX32(_ea) = (r_esi);
    }
    /* 004024a3 mov mov.d [esp + 0x304], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x304u;
    MX32(_ea) = (r_esi);
    }
    /* 004024aa mov mov.d [esp + 0x1d0], 7 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1d0u;
    MX32(_ea) = (0x7u);
    }
    /* 004024b5 mov mov.d [esp + 0x1d4], 0x4057d4 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1d4u;
    MX32(_ea) = (0x4057d4u);
    }
    /* 004024c0 mov mov.d [esp + 0x1d8], 0x4057f4 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1d8u;
    MX32(_ea) = (0x4057f4u);
    }
    /* 004024cb mov mov.d [esp + 0x1e4], 0x20000000 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1e4u;
    MX32(_ea) = (0x20000000u);
    }
    /* 004024d6 lea lea eax, [esp + 0x1d0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1d0u;
    r_eax = (_ea);
    }
    /* 004024dd mov mov.d [ecx], eax */
    { u32 _ea = (r_ecx);
    M32(_ea) = (r_eax);
    }
    /* 004024df mov mov.d eax, [0x40516c] */
    { u32 _ea = (0x40516cu);
    r_eax = (M32(_ea));
    }
    /* 004024e4 mov mov.d [eax], edx */
    { u32 _ea = (r_eax);
    M32(_ea) = (r_edx);
    }
    /* 004024e6 mov mov.d ecx, [0x405168] */
    { u32 _ea = (0x405168u);
    r_ecx = (M32(_ea));
    }
    /* 004024ec mov mov.d [ecx], 4 */
    { u32 _ea = (r_ecx);
    M32(_ea) = (0x4u);
    }
    /* 004024f2 mov mov.d edx, [0x405164] */
    { u32 _ea = (0x405164u);
    r_edx = (M32(_ea));
    }
    /* 004024f8 push push 0x50500 */
    r_esp -= 4; MX32(r_esp) = (0x50500u);
    /* 004024fd mov mov.b [edx], 1 */
    { u32 _ea = (r_edx);
    M8(_ea) = (0x1u);
    }
    /* 00402500 call call.d [0x405200] */
    { u32 _ea = (0x405200u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402506u;
    { enum { x_sm_ = 0x2f, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402506u; }
    }
    /* 00402506 mov mov.d ebp, [0x405220] */
    { u32 _ea = (0x405220u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 0040250c mov mov.d [esp + 0x3c], 0x405a08 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    MX32(_ea) = (0x405a08u);
    }
    /* 00402514 mov mov.d [esp + 0x48], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402518 mov mov.d [esp + 0x4c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4cu;
    MX32(_ea) = (r_ebx);
    }
    /* 0040251c mov mov.d [esp + 0x50], 0x4059f4 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x50u;
    MX32(_ea) = (0x4059f4u);
    }
    /* 00402524 mov mov.d [esp + 0x54], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x54u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402528 mov mov.d [esp + 0x58], 0x4059e4 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    MX32(_ea) = (0x4059e4u);
    }
    /* 00402530 mov mov.d [esp + 0x5c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x5cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402534 mov mov.d [esp + 0x70], 0x4059d8 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x70u;
    MX32(_ea) = (0x4059d8u);
    }
    /* 0040253c call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40253eu;
    { enum { x_sm_ = 0x10, x_fm_ = 0x1 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40253eu; }
    /* 0040253e mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402540 mov mov.d edi, [0x405208] */
    { u32 _ea = (0x405208u);
    r_edi = (M32(_ea));
    }
    /* 00402546 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402547 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402549u;
    { enum { x_sm_ = 0x41, x_fm_ = 0x1 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402549u; }
    /* 00402549 mov mov.d ecx, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_ecx = (M32(_ea));
    }
    /* 0040254f mov mov.d [esp + 0x68], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x68u;
    MX32(_ea) = (r_eax);
    }
    /* 00402553 mov mov.d edx, [ecx + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x4cu;
    r_edx = (MX32(_ea));
    }
    /* 00402556 add add esp, 8 */
    r_esp += 0x8u;
    /* 00402559 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040255a lea lea ecx, [esp + 0x80] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x80u;
    r_ecx = (_ea);
    }
    /* 00402561 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402567u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402567u; }
    }
    /* 00402567 call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40256du;
    { enum { x_sm_ = 0x0, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40256du; }
    }
    /* 0040256d mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 0040256f push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402570 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402572u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x11 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402572u; }
    /* 00402572 mov mov.d [esp + 0x14], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_eax);
    }
    /* 00402576 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402578u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x41 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402578u; }
    /* 00402578 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 0040257a push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040257b call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40257du;
    { enum { x_sm_ = 0x2, x_fm_ = 0x21 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40257du; }
    /* 0040257d add add esp, 8 */
    r_esp += 0x8u;
    /* 00402580 cmp cmp.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402584 jne jne +0x6 */
    if (((u32)cc_a != (u32)cc_b)) goto L_0040258c;
    /* 00402586 mov mov.d eax, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 0040258a jmp jmp +0xe */
    goto L_0040259a;
L_0040258c:
    /* 0040258c call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402592u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402592u; }
    }
    /* 00402592 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 00402594 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402595 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402597u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x21 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402597u; }
    /* 00402597 add add esp, 4 */
    r_esp += 0x4u;
L_0040259a:
    /* 0040259a push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040259b lea lea ecx, [esp + 0x80] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x80u;
    r_ecx = (_ea);
    }
    /* 004025a2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004025a3 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004025a4 lea lea edx, [esp + 0x368] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x368u;
    r_edx = (_ea);
    }
    /* 004025ab push push 0x13 */
    r_esp -= 4; MX32(r_esp) = (0x13u);
    /* 004025ad push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004025ae call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025b4u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025b4u; }
    }
    /* 004025b4 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004025b6 call call.d [0x405160] */
    { u32 _ea = (0x405160u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025bcu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025bcu; }
    }
    /* 004025bc lea lea ecx, [esp + 0x7c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7cu;
    r_ecx = (_ea);
    }
    /* 004025c0 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025c6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025c6u; }
    }
    /* 004025c6 mov mov.d eax, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_eax = (M32(_ea));
    }
    /* 004025cb mov mov.d ecx, [eax + 0x44] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x44u;
    r_ecx = (MX32(_ea));
    }
    /* 004025ce push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004025cf lea lea ecx, [esp + 0x88] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x88u;
    r_ecx = (_ea);
    }
    /* 004025d6 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025dcu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025dcu; }
    }
    /* 004025dc call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025e2u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025e2u; }
    }
    /* 004025e2 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004025e4 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004025e5 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025e7u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x11 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025e7u; }
    /* 004025e7 mov mov.d [esp + 0x14], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_eax);
    }
    /* 004025eb call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025edu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x41 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025edu; }
    /* 004025ed mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004025ef push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004025f0 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4025f2u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x21 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4025f2u; }
    /* 004025f2 add add esp, 8 */
    r_esp += 0x8u;
    /* 004025f5 cmp cmp.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004025f9 jne jne +0x6 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00402601;
    /* 004025fb mov mov.d eax, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 004025ff jmp jmp +0xe */
    goto L_0040260f;
L_00402601:
    /* 00402601 call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402607u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402607u; }
    }
    /* 00402607 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00402609 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040260a call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40260cu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x21 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40260cu; }
    /* 0040260c add add esp, 4 */
    r_esp += 0x4u;
L_0040260f:
    /* 0040260f push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00402610 lea lea edx, [esp + 0x88] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x88u;
    r_edx = (_ea);
    }
    /* 00402617 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402618 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402619 lea lea eax, [esp + 0x374] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x374u;
    r_eax = (_ea);
    }
    /* 00402620 push push 0x11 */
    r_esp -= 4; MX32(r_esp) = (0x11u);
    /* 00402622 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402623 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402629u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402629u; }
    }
    /* 00402629 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040262b call call.d [0x405160] */
    { u32 _ea = (0x405160u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402631u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402631u; }
    }
    /* 00402631 lea lea ecx, [esp + 0x84] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x84u;
    r_ecx = (_ea);
    }
    /* 00402638 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40263eu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40263eu; }
    }
    /* 0040263e call call.d [0x4053bc] */
    { u32 _ea = (0x4053bcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402644u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402644u; }
    }
    /* 00402644 call call.d [0x405358] */
    { u32 _ea = (0x405358u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40264au;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40264au; }
    }
    /* 0040264a call call.d [0x405138] */
    { u32 _ea = (0x405138u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402650u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402650u; }
    }
    /* 00402650 call call.d [0x4053ac] */
    { u32 _ea = (0x4053acu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402656u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402656u; }
    }
    /* 00402656 call call.d [0x405150] */
    { u32 _ea = (0x405150u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40265cu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40265cu; }
    }
    /* 0040265c mov mov.d ecx, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_ecx = (MX32(_ea));
    }
    /* 00402660 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402661 call call.d [0x4053b4] */
    { u32 _ea = (0x4053b4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402667u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402667u; }
    }
    /* 00402667 call call.d [0x40515c] */
    { u32 _ea = (0x40515cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40266du;
    { enum { x_sm_ = 0x0, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40266du; }
    }
    /* 0040266d mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 0040266f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402670 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402672u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402672u; }
    /* 00402672 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402673 call call.d [0x405140] */
    { u32 _ea = (0x405140u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402679u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402679u; }
    }
    /* 00402679 call call.d [0x405018] */
    { u32 _ea = (0x405018u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40267fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40267fu; }
    }
    /* 0040267f mov mov.d eax, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_eax = (MX32(_ea));
    }
    /* 00402683 mov mov.d ecx, [esp + 0x7d0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7d0u;
    r_ecx = (MX32(_ea));
    }
    /* 0040268a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040268b push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040268c call call.d [0x405028] */
    { u32 _ea = (0x405028u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402692u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402692u; }
    }
    /* 00402692 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 00402695 call call.d [0x405030] */
    { u32 _ea = (0x405030u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40269bu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40269bu; }
    }
    /* 0040269b call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4026a1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4026a1u; }
    }
    /* 004026a1 mov mov.d edi, [eax + 0x44] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x44u;
    r_edi = (MX32(_ea));
    }
    /* 004026a4 mov mov.d ebp, [0x405158] */
    { u32 _ea = (0x405158u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 004026aa push push 2 */
    r_esp -= 4; MX32(r_esp) = (0x2u);
    /* 004026ac push push 0x40581c */
    r_esp -= 4; MX32(r_esp) = (0x40581cu);
    /* 004026b1 push push 0x40582c */
    r_esp -= 4; MX32(r_esp) = (0x40582cu);
    /* 004026b6 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 004026b8 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4026bau;
    { enum { x_sm_ = 0x52, x_fm_ = 0x50 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4026bau; }
    /* 004026ba push push 2 */
    r_esp -= 4; MX32(r_esp) = (0x2u);
    /* 004026bc push push 0x405838 */
    r_esp -= 4; MX32(r_esp) = (0x405838u);
    /* 004026c1 push push 0x405844 */
    r_esp -= 4; MX32(r_esp) = (0x405844u);
    /* 004026c6 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 004026c8 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4026cau;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4026cau; }
    /* 004026ca push push 0x405850 */
    r_esp -= 4; MX32(r_esp) = (0x405850u);
    /* 004026cf lea lea edx, [esp + 0x98] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x98u;
    r_edx = (_ea);
    }
    /* 004026d6 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004026d7 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 004026d9 call call.d [0x4051ec] */
    { u32 _ea = (0x4051ecu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4026dfu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x4a }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4026dfu; }
    }
    /* 004026df mov mov.d eax, [esp + 0x94] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x94u;
    r_eax = (MX32(_ea));
    }
    /* 004026e6 mov mov.d eax, [eax + 0x8] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 004026e9 xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 004026eb cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004026ed jle jle +0x8 */
    if (((s32)cc_a <= (s32)cc_b)) goto L_004026f7;
    /* 004026ef nop nop */
L_004026f0:
    /* 004026f0 add add ecx, 1 */
    { u32 _a = (r_ecx), _b = (0x1u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004026f3 cmp cmp ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004026f5 jl jl -0x7 */
    if (((s32)cc_a < (s32)cc_b)) goto L_004026f0;
L_004026f7:
    /* 004026f7 push push 0x40585c */
    r_esp -= 4; MX32(r_esp) = (0x40585cu);
    /* 004026fc lea lea ecx, [esp + 0xb8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb8u;
    r_ecx = (_ea);
    }
    /* 00402703 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402704 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402706 call call.d [0x405284] */
    { u32 _ea = (0x405284u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40270cu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40270cu; }
    }
    /* 0040270c mov mov.d edx, [esp + 0xb4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb4u;
    r_edx = (MX32(_ea));
    }
    /* 00402713 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402714 call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40271au;
    { enum { x_sm_ = 0x4, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40271au; }
    }
    /* 0040271a add add esp, 4 */
    r_esp += 0x4u;
    /* 0040271d push push 0x405868 */
    r_esp -= 4; MX32(r_esp) = (0x405868u);
    /* 00402722 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402724 call call.d [0x4051e0] */
    { u32 _ea = (0x4051e0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40272au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40272au; }
    }
    /* 0040272a mov mov.d eax, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 0040272e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040272f lea lea ecx, [esp + 0x3a8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3a8u;
    r_ecx = (_ea);
    }
    /* 00402736 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402737 call call.d [0x40534c] */
    { u32 _ea = (0x40534cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40273du;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40273du; }
    }
    /* 0040273d mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 0040273f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402740 call call.d [0x405350] */
    { u32 _ea = (0x405350u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402746u;
    { enum { x_sm_ = 0x4, x_fm_ = 0xf }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402746u; }
    }
    /* 00402746 mov mov ebp, eax */
    r_ebp = (r_eax);
    /* 00402748 add add esp, 0xc */
    r_esp += 0xcu;
    /* 0040274b cmp cmp.d [esp + 0x7c4], 2 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7c4u;
    { u32 _a = (MX32(_ea)), _b = (0x2u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402753 mov mov.d [esp + 0xb8], ebp */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb8u;
    MX32(_ea) = (r_ebp);
    }
    /* 0040275a mov mov.d [ebp + 0x54], 0x401030 */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x54u;
    MX32(_ea) = (0x401030u);
    }
    /* 00402761 mov mov edi, 0x5a */
    r_edi = (0x5au);
    /* 00402766 jne jne +0x5a */
    if (((u32)cc_a != (u32)cc_b)) goto L_004027c2;
    /* 00402768 mov mov.d eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (MX32(_ea));
    }
    /* 0040276c mov mov.d edi, [eax + 0x4] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x4u;
    r_edi = (MX32(_ea));
    }
    /* 0040276f xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00402771 xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00402773 cmp cmp.b [edi], bl */
    { u32 _ea = (r_edi);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402775 je je +0x2a */
    if (((u8)cc_a == (u8)cc_b)) goto L_004027a1;
L_00402777:
    /* 00402777 cmp cmp.b [eax + edi], 0x3a */
    { u32 _ea = (r_eax + r_edi);
    { u32 _a = (M8(_ea)), _b = (0x3au), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040277b jne jne +0x1c */
    if (((u8)cc_a != (u8)cc_b)) goto L_00402799;
    /* 0040277d lea lea ecx, [ecx] */
    { u32 _ea = (r_ecx);
    r_ecx = (_ea);
    }
L_00402780:
    /* 00402780 mov mov.b dl, [eax + edi + 0x1] */
    { XEA_T _ea = (XEA_T)((u32)(r_eax + r_edi)) + 0x1u;
    SET8L(r_edx, MX8(_ea));
    }
    /* 00402784 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00402787 mov mov.b [esp + ecx + 0x3b0], dl */
    { XEA_T _ea = (XEA_T)((u32)(r_esp + r_ecx)) + 0x3b0u;
    MX8(_ea) = ((r_edx & 0xffu));
    }
    /* 0040278e add add ecx, 1 */
    { u32 _a = (r_ecx), _b = (0x1u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00402791 cmp cmp.b [eax + edi], bl */
    { u32 _ea = (r_eax + r_edi);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402794 jne jne -0x16 */
    if (((u8)cc_a != (u8)cc_b)) goto L_00402780;
    /* 00402796 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
L_00402799:
    /* 00402799 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 0040279c cmp cmp.b [eax + edi], bl */
    { u32 _ea = (r_eax + r_edi);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040279f jne jne -0x2a */
    if (((u8)cc_a != (u8)cc_b)) goto L_00402777;
L_004027a1:
    /* 004027a1 lea lea eax, [esp + 0x3b0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3b0u;
    r_eax = (_ea);
    }
    /* 004027a8 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004027a9 call call.d [0x4050bc] */
    { u32 _ea = (0x4050bcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4027afu;
    { enum { x_sm_ = 0x57, x_fm_ = 0x19 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4027afu; }
    }
    /* 004027af mov mov edi, eax */
    r_edi = (r_eax);
    /* 004027b1 add add esp, 4 */
    r_esp += 0x4u;
    /* 004027b4 cmp cmp edi, 0x5a */
    { u32 _a = (r_edi), _b = (0x5au), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004027b7 jg jg +0x4 */
    if (((s32)cc_a > (s32)cc_b)) goto L_004027bd;
    /* 004027b9 cmp cmp edi, ebx */
    { u32 _a = (r_edi), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004027bb jg jg +0x5 */
    if (((s32)cc_a > (s32)cc_b)) goto L_004027c2;
L_004027bd:
    /* 004027bd mov mov edi, 0x5a */
    r_edi = (0x5au);
L_004027c2:
    /* 004027c2 call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4027c8u;
    { enum { x_sm_ = 0x50, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4027c8u; }
    }
    /* 004027c8 mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004027cb push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004027cc push push 0x405898 */
    r_esp -= 4; MX32(r_esp) = (0x405898u);
    /* 004027d1 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004027d3 call call.d [0x405268] */
    { u32 _ea = (0x405268u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4027d9u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4027d9u; }
    }
    /* 004027d9 mov mov.d edi, [0x405244] */
    { u32 _ea = (0x405244u);
    r_edi = (M32(_ea));
    }
    /* 004027df mov mov.b [esp + 0x27], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x27u;
    MX8(_ea) = ((r_ebx & 0xffu));
    }
    /* 004027e3 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4027e5u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x9 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4027e5u; }
    /* 004027e5 mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004027e8 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004027e9 lea lea ecx, [esp + 0x2b] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2bu;
    r_ecx = (_ea);
    }
    /* 004027ed push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004027ee push push 0x4058ac */
    r_esp -= 4; MX32(r_esp) = (0x4058acu);
    /* 004027f3 lea lea edx, [esp + 0x3b8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3b8u;
    r_edx = (_ea);
    }
    /* 004027fa push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004027fb mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004027fd call call.d [0x40526c] */
    { u32 _ea = (0x40526cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402803u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x18 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402803u; }
    }
    /* 00402803 cmp cmp.b [esp + 0x27], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x27u;
    { u32 _a = (MX8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402807 mov mov.d eax, [ebp] */
    { u32 _ea = (r_ebp);
    r_eax = (M32(_ea));
    }
    /* 0040280a mov mov.d edx, [eax + 0x78] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x78u;
    r_edx = (MX32(_ea));
    }
    /* 0040280d push push 0x20 */
    r_esp -= 4; MX32(r_esp) = (0x20u);
    /* 0040280f mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00402811 je je +0xd */
    if (((u8)cc_a == (u8)cc_b)) goto L_00402820;
    /* 00402813 push push 0x1e0 */
    r_esp -= 4; MX32(r_esp) = (0x1e0u);
    /* 00402818 push push 0x280 */
    r_esp -= 4; MX32(r_esp) = (0x280u);
    /* 0040281d push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040281e jmp jmp +0xc */
    goto L_0040282c;
L_00402820:
    /* 00402820 push push 0x300 */
    r_esp -= 4; MX32(r_esp) = (0x300u);
    /* 00402825 push push 0x400 */
    r_esp -= 4; MX32(r_esp) = (0x400u);
    /* 0040282a push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
L_0040282c:
    /* 0040282c call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40282eu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x10 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40282eu; }
    /* 0040282e mov mov.d eax, [ebp] */
    { u32 _ea = (r_ebp);
    r_eax = (M32(_ea));
    }
    /* 00402831 mov mov.d edx, [eax + 0x50] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x50u;
    r_edx = (MX32(_ea));
    }
    /* 00402834 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00402836 call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402838u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x8 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402838u; }
    /* 00402838 push push 0x65 */
    r_esp -= 4; MX32(r_esp) = (0x65u);
    /* 0040283a push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040283b call call.d [0x405078] */
    { u32 _ea = (0x405078u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402841u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402841u; }
    }
    /* 00402841 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402842 call call.d [0x405124] */
    { u32 _ea = (0x405124u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402848u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402848u; }
    }
    /* 00402848 mov mov.d ecx, [ebp + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x4cu;
    r_ecx = (MX32(_ea));
    }
    /* 0040284b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040284c push push -0xe */
    r_esp -= 4; MX32(r_esp) = (0xfffffff2u);
    /* 0040284e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040284f call call.d [0x405128] */
    { u32 _ea = (0x405128u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402855u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x48 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402855u; }
    }
    /* 00402855 mov mov.b [esp + 0x26], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x26u;
    MX8(_ea) = ((r_ebx & 0xffu));
    }
    /* 00402859 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40285bu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40285bu; }
    /* 0040285b mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 0040285e push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00402860 lea lea ecx, [esp + 0x2a] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2au;
    r_ecx = (_ea);
    }
    /* 00402864 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402865 push push 0x4058bc */
    r_esp -= 4; MX32(r_esp) = (0x4058bcu);
    /* 0040286a push push 0x4059d4 */
    r_esp -= 4; MX32(r_esp) = (0x4059d4u);
    /* 0040286f lea lea edx, [esp + 0x3a8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3a8u;
    r_edx = (_ea);
    }
    /* 00402876 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402877 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402879 call call.d [0x405240] */
    { u32 _ea = (0x405240u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40287fu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40287fu; }
    }
    /* 0040287f cmp cmp.b [esp + 0x26], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x26u;
    { u32 _a = (MX8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402883 je je +0x2d */
    if (((u8)cc_a == (u8)cc_b)) goto L_004028b2;
    /* 00402885 mov mov.d edi, [0x40504c] */
    { u32 _ea = (0x40504cu);
    r_edi = (M32(_ea));
    }
    /* 0040288b push push 0x401380 */
    r_esp -= 4; MX32(r_esp) = (0x401380u);
    /* 00402890 push push 0xb0 */
    r_esp -= 4; MX32(r_esp) = (0xb0u);
    /* 00402895 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402897u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402897u; }
    /* 00402897 push push 0x401380 */
    r_esp -= 4; MX32(r_esp) = (0x401380u);
    /* 0040289c push push 0xb1 */
    r_esp -= 4; MX32(r_esp) = (0xb1u);
    /* 004028a1 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028a3u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028a3u; }
    /* 004028a3 push push 0x401380 */
    r_esp -= 4; MX32(r_esp) = (0x401380u);
    /* 004028a8 push push 0xb2 */
    r_esp -= 4; MX32(r_esp) = (0xb2u);
    /* 004028ad call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028afu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x8 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028afu; }
    /* 004028af add add esp, 0x18 */
    r_esp += 0x18u;
L_004028b2:
    /* 004028b2 mov mov.d [esp + 0xac], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xacu;
    MX32(_ea) = (r_ebx);
    }
    /* 004028b9 call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028bfu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028bfu; }
    }
    /* 004028bf mov mov.d eax, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 004028c2 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 004028c4 lea lea ecx, [esp + 0xb0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb0u;
    r_ecx = (_ea);
    }
    /* 004028cb push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004028cc push push 0x4058c4 */
    r_esp -= 4; MX32(r_esp) = (0x4058c4u);
    /* 004028d1 push push 0x4059d4 */
    r_esp -= 4; MX32(r_esp) = (0x4059d4u);
    /* 004028d6 lea lea edx, [esp + 0x318] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x318u;
    r_edx = (_ea);
    }
    /* 004028dd push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004028de mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004028e0 call call.d [0x405248] */
    { u32 _ea = (0x405248u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028e6u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028e6u; }
    }
    /* 004028e6 mov mov.d eax, [esp + 0xac] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xacu;
    r_eax = (MX32(_ea));
    }
    /* 004028ed push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004028ee call call.d [0x405130] */
    { u32 _ea = (0x405130u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028f4u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028f4u; }
    }
    /* 004028f4 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004028f5 mov mov.b [esp + 0x7b], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7bu;
    MX8(_ea) = ((r_ebx & 0xffu));
    }
    /* 004028f9 call call.d [0x40536c] */
    { u32 _ea = (0x40536cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4028ffu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4028ffu; }
    }
    /* 004028ff mov mov edi, eax */
    r_edi = (r_eax);
    /* 00402901 add add esp, 8 */
    r_esp += 0x8u;
    /* 00402904 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00402905 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402907 mov mov.d [esp + 0x38], edi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    MX32(_ea) = (r_edi);
    }
    /* 0040290b call call.d [0x405380] */
    { u32 _ea = (0x405380u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402911u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402911u; }
    }
    /* 00402911 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402913 call call.d [0x405384] */
    { u32 _ea = (0x405384u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402919u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402919u; }
    }
    /* 00402919 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 0040291b call call.d [0x405388] */
    { u32 _ea = (0x405388u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402921u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402921u; }
    }
    /* 00402921 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402923 call call.d [0x40538c] */
    { u32 _ea = (0x40538cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402929u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402929u; }
    }
    /* 00402929 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040292a call call.d [0x405048] */
    { u32 _ea = (0x405048u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402930u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402930u; }
    }
    /* 00402930 mov mov.d ecx, [esp + 0x64] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x64u;
    r_ecx = (MX32(_ea));
    }
    /* 00402934 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402935 lea lea edx, [esp + 0x31c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x31cu;
    r_edx = (_ea);
    }
    /* 0040293c push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 0040293e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040293f call call.d [0x405288] */
    { u32 _ea = (0x405288u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402945u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402945u; }
    }
    /* 00402945 mov mov.d [esp + 0x2c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402949 call call.d [0x405220] */
    { u32 _ea = (0x405220u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40294fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40294fu; }
    }
    /* 0040294f mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402951 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402952 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402958u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402958u; }
    }
    /* 00402958 mov mov ebp, eax */
    r_ebp = (r_eax);
    /* 0040295a add add esp, 0x14 */
    r_esp += 0x14u;
    /* 0040295d cmp cmp ebp, ebx */
    { u32 _a = (r_ebp), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040295f je je +0x11d */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402a82;
    /* 00402965 mov mov.d ecx, [0x40528c] */
    { u32 _ea = (0x40528cu);
    r_ecx = (M32(_ea));
    }
    /* 0040296b mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 0040296d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040296e mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00402970 call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402976u;
    { enum { x_sm_ = 0x13, x_fm_ = 0x19 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402976u; }
    }
    /* 00402976 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402978 je je +0x104 */
    if (((u8)cc_r == 0)) goto L_00402a82;
    /* 0040297e mov mov.d eax, [ebp] */
    { u32 _ea = (r_ebp);
    r_eax = (M32(_ea));
    }
    /* 00402981 lea lea edx, [esp + 0xbc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xbcu;
    r_edx = (_ea);
    }
    /* 00402988 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402989 mov mov.d edx, [eax + 0x48] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x48u;
    r_edx = (MX32(_ea));
    }
    /* 0040298c mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 0040298e call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402990u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402990u; }
    /* 00402990 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402992 call call.d [0x405290] */
    { u32 _ea = (0x405290u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402998u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402998u; }
    }
    /* 00402998 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 0040299a cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040299c mov mov.d [esp + 0x18], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_eax);
    }
    /* 004029a0 je je +0x1c */
    if (((u32)cc_a == (u32)cc_b)) goto L_004029be;
    /* 004029a2 mov mov.d eax, [0x40528c] */
    { u32 _ea = (0x40528cu);
    r_eax = (M32(_ea));
    }
    /* 004029a7 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 004029a9 mov mov.d ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (MX32(_ea));
    }
    /* 004029ad push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004029ae call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4029b4u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4029b4u; }
    }
    /* 004029b4 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004029b6 je je +0x6 */
    if (((u8)cc_r == 0)) goto L_004029be;
    /* 004029b8 mov mov.d eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (MX32(_ea));
    }
    /* 004029bc jmp jmp +0x2 */
    goto L_004029c0;
L_004029be:
    /* 004029be xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
L_004029c0:
    /* 004029c0 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004029c1 lea lea ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (_ea);
    }
    /* 004029c5 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004029c6 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4029ccu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4029ccu; }
    }
    /* 004029cc mov mov.d edx, [esp + 0xc4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xc4u;
    r_edx = (MX32(_ea));
    }
    /* 004029d3 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004029d4 call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4029dau;
    { enum { x_sm_ = 0x4, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4029dau; }
    }
    /* 004029da mov mov.d ecx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_ecx = (MX32(_ea));
    }
    /* 004029de mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 004029e0 mov mov.d eax, [eax + 0x88] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x88u;
    r_eax = (MX32(_ea));
    }
    /* 004029e6 add add esp, 0xc */
    r_esp += 0xcu;
    /* 004029e9 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 004029ea lea lea edx, [esp + 0x394] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x394u;
    r_edx = (_ea);
    }
    /* 004029f1 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004029f2 call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4029f4u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4029f4u; }
    /* 004029f4 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 004029f6 lea lea ecx, [esp + 0x320] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x320u;
    r_ecx = (_ea);
    }
    /* 004029fd push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004029fe mov mov.d ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (MX32(_ea));
    }
    /* 00402a02 call call.d [0x405294] */
    { u32 _ea = (0x405294u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a08u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a08u; }
    }
    /* 00402a08 mov mov.d ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (MX32(_ea));
    }
    /* 00402a0c mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 00402a0e mov mov.d edx, [edx + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x4cu;
    r_edx = (MX32(_ea));
    }
    /* 00402a11 lea lea eax, [esp + 0x364] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x364u;
    r_eax = (_ea);
    }
    /* 00402a18 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402a19 call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a1bu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a1bu; }
    /* 00402a1b mov mov.d eax, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_eax = (M32(_ea));
    }
    /* 00402a20 mov mov.d ecx, [eax + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x1cu;
    r_ecx = (MX32(_ea));
    }
    /* 00402a23 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402a24 lea lea edx, [esp + 0x3c0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3c0u;
    r_edx = (_ea);
    }
    /* 00402a2b push push 0x4058ec */
    r_esp -= 4; MX32(r_esp) = (0x4058ecu);
    /* 00402a30 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402a31 call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a37u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a37u; }
    }
    /* 00402a37 add add esp, 0xc */
    r_esp += 0xcu;
    /* 00402a3a lea lea eax, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_eax = (_ea);
    }
    /* 00402a41 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402a42 lea lea ecx, [esp + 0x94] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x94u;
    r_ecx = (_ea);
    }
    /* 00402a49 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a4fu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a4fu; }
    }
    /* 00402a4f mov mov.d edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (MX32(_ea));
    }
    /* 00402a53 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00402a54 lea lea ecx, [esp + 0x94] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x94u;
    r_ecx = (_ea);
    }
    /* 00402a5b push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402a5c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402a5d lea lea eax, [esp + 0x330] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x330u;
    r_eax = (_ea);
    }
    /* 00402a64 push push 0x7f */
    r_esp -= 4; MX32(r_esp) = (0x7fu);
    /* 00402a66 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402a67 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a6du;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a6du; }
    }
    /* 00402a6d mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402a6f call call.d [0x405160] */
    { u32 _ea = (0x405160u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a75u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a75u; }
    }
    /* 00402a75 lea lea ecx, [esp + 0x90] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x90u;
    r_ecx = (_ea);
    }
    /* 00402a7c call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a82u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x18 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a82u; }
    }
L_00402a82:
    /* 00402a82 mov mov.d [esp + 0x20], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402a86 call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a8cu;
    { enum { x_sm_ = 0x10, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a8cu; }
    }
    /* 00402a8c mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00402a8e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402a8f call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402a95u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402a95u; }
    }
    /* 00402a95 mov mov ebp, eax */
    r_ebp = (r_eax);
    /* 00402a97 add add esp, 4 */
    r_esp += 0x4u;
    /* 00402a9a cmp cmp ebp, ebx */
    { u32 _a = (r_ebp), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00402a9c je je +0x1c9 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402c6b;
    /* 00402aa2 mov mov.d edx, [0x40528c] */
    { u32 _ea = (0x40528cu);
    r_edx = (M32(_ea));
    }
    /* 00402aa8 mov mov.d eax, [edx] */
    { u32 _ea = (r_edx);
    r_eax = (M32(_ea));
    }
    /* 00402aaa push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402aab mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00402aad call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ab3u;
    { enum { x_sm_ = 0x17, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ab3u; }
    }
    /* 00402ab3 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402ab5 je je +0x1b0 */
    if (((u8)cc_r == 0)) goto L_00402c6b;
    /* 00402abb call call.d [0x40520c] */
    { u32 _ea = (0x40520cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ac1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ac1u; }
    }
    /* 00402ac1 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402ac3 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402ac4 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402acau;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402acau; }
    }
    /* 00402aca mov mov.d [esp + 0x14], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_eax);
    }
    /* 00402ace call call.d [0x405220] */
    { u32 _ea = (0x405220u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ad4u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ad4u; }
    }
    /* 00402ad4 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00402ad6 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402ad7 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402addu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402addu; }
    }
    /* 00402add add add esp, 8 */
    r_esp += 0x8u;
    /* 00402ae0 cmp cmp.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402ae4 jne jne +0x18 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00402afe;
    /* 00402ae6 mov mov.d edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (MX32(_ea));
    }
    /* 00402aea push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402aeb lea lea eax, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_eax = (_ea);
    }
    /* 00402aef push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402af0 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402af6u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402af6u; }
    }
    /* 00402af6 add add esp, 8 */
    r_esp += 0x8u;
    /* 00402af9 jmp jmp +0x9e */
    goto L_00402b9c;
L_00402afe:
    /* 00402afe mov mov.d edx, [ebp] */
    { u32 _ea = (r_ebp);
    r_edx = (M32(_ea));
    }
    /* 00402b01 mov mov.d eax, [edx + 0x48] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x48u;
    r_eax = (MX32(_ea));
    }
    /* 00402b04 lea lea ecx, [esp + 0xc0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xc0u;
    r_ecx = (_ea);
    }
    /* 00402b0b push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402b0c mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00402b0e call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b10u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b10u; }
    /* 00402b10 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402b12 call call.d [0x405290] */
    { u32 _ea = (0x405290u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b18u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b18u; }
    }
    /* 00402b18 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402b1a cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00402b1c mov mov.d [esp + 0x18], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_eax);
    }
    /* 00402b20 je je +0x1d */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402b3f;
    /* 00402b22 mov mov.d ecx, [0x40528c] */
    { u32 _ea = (0x40528cu);
    r_ecx = (M32(_ea));
    }
    /* 00402b28 mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 00402b2a mov mov.d ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (MX32(_ea));
    }
    /* 00402b2e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b2f call call.d [0x405328] */
    { u32 _ea = (0x405328u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b35u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b35u; }
    }
    /* 00402b35 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00402b37 je je +0x6 */
    if (((u8)cc_r == 0)) goto L_00402b3f;
    /* 00402b39 mov mov.d eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (MX32(_ea));
    }
    /* 00402b3d jmp jmp +0x2 */
    goto L_00402b41;
L_00402b3f:
    /* 00402b3f xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
L_00402b41:
    /* 00402b41 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b42 lea lea edx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_edx = (_ea);
    }
    /* 00402b46 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402b47 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b4du;
    { enum { x_sm_ = 0x5, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b4du; }
    }
    /* 00402b4d mov mov.d eax, [esp + 0xc8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xc8u;
    r_eax = (MX32(_ea));
    }
    /* 00402b54 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b55 call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b5bu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b5bu; }
    }
    /* 00402b5b mov mov.d ecx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_ecx = (MX32(_ea));
    }
    /* 00402b5f mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 00402b61 mov mov.d edx, [edx + 0x88] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x88u;
    r_edx = (MX32(_ea));
    }
    /* 00402b67 add add esp, 0xc */
    r_esp += 0xcu;
    /* 00402b6a push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00402b6b lea lea eax, [esp + 0x398] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x398u;
    r_eax = (_ea);
    }
    /* 00402b72 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b73 call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b75u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b75u; }
    /* 00402b75 mov mov.d ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (MX32(_ea));
    }
    /* 00402b79 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00402b7b lea lea eax, [esp + 0x330] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x330u;
    r_eax = (_ea);
    }
    /* 00402b82 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b83 call call.d [0x405294] */
    { u32 _ea = (0x405294u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b89u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b89u; }
    }
    /* 00402b89 mov mov.d ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (MX32(_ea));
    }
    /* 00402b8d mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 00402b8f mov mov.d edx, [edx + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x4cu;
    r_edx = (MX32(_ea));
    }
    /* 00402b92 lea lea eax, [esp + 0x36c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x36cu;
    r_eax = (_ea);
    }
    /* 00402b99 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402b9a call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402b9cu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402b9cu; }
L_00402b9c:
    /* 00402b9c mov mov.d eax, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_eax = (M32(_ea));
    }
    /* 00402ba1 mov mov.d ecx, [eax + 0x44] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x44u;
    r_ecx = (MX32(_ea));
    }
    /* 00402ba4 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402ba5 lea lea edx, [esp + 0x3c0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3c0u;
    r_edx = (_ea);
    }
    /* 00402bac push push 0x405900 */
    r_esp -= 4; MX32(r_esp) = (0x405900u);
    /* 00402bb1 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402bb2 call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402bb8u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402bb8u; }
    }
    /* 00402bb8 mov mov.d ebp, [0x405338] */
    { u32 _ea = (0x405338u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 00402bbe add add esp, 0xc */
    r_esp += 0xcu;
    /* 00402bc1 lea lea eax, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_eax = (_ea);
    }
    /* 00402bc8 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402bc9 lea lea ecx, [esp + 0xa8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa8u;
    r_ecx = (_ea);
    }
    /* 00402bd0 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402bd2u;
    { enum { x_sm_ = 0x13, x_fm_ = 0x20 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402bd2u; }
    /* 00402bd2 mov mov.d edx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_edx = (MX32(_ea));
    }
    /* 00402bd6 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00402bd7 lea lea ecx, [esp + 0xa8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa8u;
    r_ecx = (_ea);
    }
    /* 00402bde push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402bdf push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402be0 lea lea eax, [esp + 0x340] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x340u;
    r_eax = (_ea);
    }
    /* 00402be7 push push 0x7d */
    r_esp -= 4; MX32(r_esp) = (0x7du);
    /* 00402be9 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402bea call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402bf0u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402bf0u; }
    }
    /* 00402bf0 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402bf2 call call.d [0x405160] */
    { u32 _ea = (0x405160u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402bf8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402bf8u; }
    }
    /* 00402bf8 lea lea ecx, [esp + 0xa4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa4u;
    r_ecx = (_ea);
    }
    /* 00402bff call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c05u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c05u; }
    }
    /* 00402c05 mov mov.d ecx, [0x40521c] */
    { u32 _ea = (0x40521cu);
    r_ecx = (M32(_ea));
    }
    /* 00402c0b mov mov.d edx, [ecx + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x4cu;
    r_edx = (MX32(_ea));
    }
    /* 00402c0e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402c0f lea lea eax, [esp + 0x3c0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3c0u;
    r_eax = (_ea);
    }
    /* 00402c16 push push 0x405908 */
    r_esp -= 4; MX32(r_esp) = (0x405908u);
    /* 00402c1b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402c1c call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c22u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c22u; }
    }
    /* 00402c22 add add esp, 0xc */
    r_esp += 0xcu;
    /* 00402c25 lea lea ecx, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_ecx = (_ea);
    }
    /* 00402c2c push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402c2d lea lea ecx, [esp + 0x84] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x84u;
    r_ecx = (_ea);
    }
    /* 00402c34 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c36u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c36u; }
    /* 00402c36 mov mov.d eax, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_eax = (MX32(_ea));
    }
    /* 00402c3a push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00402c3b lea lea edx, [esp + 0x84] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x84u;
    r_edx = (_ea);
    }
    /* 00402c42 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402c43 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402c44 lea lea ecx, [esp + 0x3a8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3a8u;
    r_ecx = (_ea);
    }
    /* 00402c4b push push 0x7e */
    r_esp -= 4; MX32(r_esp) = (0x7eu);
    /* 00402c4d push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402c4e call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c54u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c54u; }
    }
    /* 00402c54 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402c56 call call.d [0x405160] */
    { u32 _ea = (0x405160u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c5cu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c5cu; }
    }
    /* 00402c5c lea lea ecx, [esp + 0x80] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x80u;
    r_ecx = (_ea);
    }
    /* 00402c63 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c69u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x58 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c69u; }
    }
    /* 00402c69 jmp jmp +0x6 */
    goto L_00402c71;
L_00402c6b:
    /* 00402c6b mov mov.d ebp, [0x405338] */
    { u32 _ea = (0x405338u);
    r_ebp = (u32)(M32(_ea));
    }
L_00402c71:
    /* 00402c71 mov mov.d edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (MX32(_ea));
    }
    /* 00402c75 mov mov.d [esp + 0x3c], edi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    MX32(_ea) = (r_edi);
    }
    /* 00402c79 mov mov.d [esp + 0x5c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x5cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402c7d mov mov.d [esp + 0x64], edx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x64u;
    MX32(_ea) = (r_edx);
    }
    /* 00402c81 mov mov.d [esp + 0x18], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402c85 call call.d [0x405220] */
    { u32 _ea = (0x405220u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c8bu;
    { enum { x_sm_ = 0x14, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c8bu; }
    }
    /* 00402c8b mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402c8d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402c8e call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402c94u;
    { enum { x_sm_ = 0x1, x_fm_ = 0xd }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402c94u; }
    }
    /* 00402c94 add add esp, 4 */
    r_esp += 0x4u;
    /* 00402c97 cmp cmp.d [esp + 0x60], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402c9b je je +0x298 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402f39;
    /* 00402ca1 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ca7u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ca7u; }
    }
    /* 00402ca7 mov mov edi, eax */
    r_edi = (r_eax);
    /* 00402ca9 call call.d [0x405298] */
    { u32 _ea = (0x405298u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402cafu;
    { enum { x_sm_ = 0x40, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402cafu; }
    }
    /* 00402caf mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00402cb1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402cb2 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402cb8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402cb8u; }
    }
    /* 00402cb8 add add esp, 4 */
    r_esp += 0x4u;
    /* 00402cbb push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402cbc lea lea edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (_ea);
    }
    /* 00402cc0 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402cc1 lea lea eax, [esp + 0x344] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x344u;
    r_eax = (_ea);
    }
    /* 00402cc8 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402cc9 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402ccb call call.d [0x40529c] */
    { u32 _ea = (0x40529cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402cd1u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402cd1u; }
    }
    /* 00402cd1 mov mov.d ecx, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_ecx = (MX32(_ea));
    }
    /* 00402cd5 mov mov eax, 1 */
    r_eax = (0x1u);
    /* 00402cda mov mov.d [esp + 0xd0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xd0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402ce1 mov mov.d [esp + 0xd4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xd4u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402ce8 mov mov.d [esp + 0xd8], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xd8u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402cef mov mov.d [esp + 0xdc], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xdcu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402cf6 mov mov.d [esp + 0xe0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xe0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402cfd mov mov.d [esp + 0xe4], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xe4u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d04 mov mov.d [esp + 0xe8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xe8u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d0b mov mov.d [esp + 0xec], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xecu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d12 mov mov.d [esp + 0xf0], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xf0u;
    MX32(_ea) = (r_eax);
    }
    /* 00402d19 mov mov.d [esp + 0xf4], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xf4u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d20 mov mov.d [esp + 0xf8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xf8u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d27 mov mov.d [esp + 0xfc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xfcu;
    MX32(_ea) = (r_esi);
    }
    /* 00402d2e mov mov.d [esp + 0x100], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x100u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d35 mov mov.d [esp + 0x104], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x104u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d3c mov mov.d [esp + 0x108], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x108u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d43 mov mov.d [esp + 0x10c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d4a mov mov.d [esp + 0x110], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x110u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d51 mov mov.d [esp + 0x114], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x114u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d58 mov mov.d [esp + 0x118], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x118u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d5f mov mov.d [esp + 0x11c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x11cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402d66 mov mov.d [esp + 0x120], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x120u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d6d mov mov.d [esp + 0x124], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x124u;
    MX32(_ea) = (r_eax);
    }
    /* 00402d74 mov mov.d [esp + 0x128], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x128u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d7b mov mov.d [esp + 0x12c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x12cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402d82 mov mov.d [esp + 0x130], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x130u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d89 mov mov.d [esp + 0x134], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x134u;
    MX32(_ea) = (r_esi);
    }
    /* 00402d90 mov mov.d [esp + 0x138], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x138u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d97 mov mov.d [esp + 0x13c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x13cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402d9e mov mov.d [esp + 0x140], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x140u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402da5 mov mov.d [esp + 0x144], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x144u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402dac mov mov.d [esp + 0x148], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x148u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402db3 mov mov.d [esp + 0x14c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402dba mov mov.d [esp + 0x150], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x150u;
    MX32(_ea) = (r_esi);
    }
    /* 00402dc1 mov mov.d [esp + 0x154], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x154u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402dc8 mov mov.d [esp + 0x158], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x158u;
    MX32(_ea) = (r_eax);
    }
    /* 00402dcf mov mov.d [esp + 0x15c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x15cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402dd6 mov mov.d [esp + 0x160], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x160u;
    MX32(_ea) = (r_esi);
    }
    /* 00402ddd mov mov.d [esp + 0x164], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x164u;
    MX32(_ea) = (r_esi);
    }
    /* 00402de4 mov mov.d [esp + 0x168], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x168u;
    MX32(_ea) = (r_esi);
    }
    /* 00402deb mov mov.d [esp + 0x16c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x16cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402df2 mov mov.d [esp + 0x170], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x170u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402df9 mov mov.d [esp + 0x174], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x174u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e00 mov mov.d [esp + 0x178], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x178u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e07 mov mov.d [esp + 0x17c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x17cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e0e mov mov.d [esp + 0x180], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x180u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e15 mov mov.d [esp + 0x184], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x184u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e1c mov mov.d [esp + 0x188], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x188u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e23 mov mov.d [esp + 0x18c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18cu;
    MX32(_ea) = (r_eax);
    }
    /* 00402e2a mov mov.d [esp + 0x190], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x190u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e31 mov mov.d [esp + 0x194], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x194u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e38 mov mov.d [esp + 0x198], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x198u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e3f mov mov.d [esp + 0x19c], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x19cu;
    MX32(_ea) = (r_esi);
    }
    /* 00402e46 mov mov.d [esp + 0x1a0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1a0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e4d mov mov.d [esp + 0x1a4], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1a4u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e54 mov mov.d [esp + 0x1a8], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1a8u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e5b mov mov.d [esp + 0x1ac], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1acu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e62 mov mov.d [esp + 0x1b0], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1b0u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e69 mov mov.d [esp + 0x1b4], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1b4u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e70 mov mov.d [esp + 0x1b8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1b8u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e77 mov mov.d [esp + 0x1bc], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1bcu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402e7e mov mov.d [esp + 0x1c0], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1c0u;
    MX32(_ea) = (r_eax);
    }
    /* 00402e85 mov mov.d [esp + 0x1c4], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1c4u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e8c mov mov.d [esp + 0x1c8], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1c8u;
    MX32(_ea) = (r_esi);
    }
    /* 00402e93 mov mov.d [esp + 0x1cc], esi */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1ccu;
    MX32(_ea) = (r_esi);
    }
    /* 00402e9a mov mov.d [esp + 0xcc], 7 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xccu;
    MX32(_ea) = (0x7u);
    }
    /* 00402ea5 mov mov.d edx, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_edx = (MX32(_ea));
    }
    /* 00402ea8 mov mov.d [esp + 0xe4], edx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xe4u;
    MX32(_ea) = (r_edx);
    }
    /* 00402eaf call call.d [0x4052a0] */
    { u32 _ea = (0x4052a0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402eb5u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402eb5u; }
    }
    /* 00402eb5 mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00402eb7 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402eb8 call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ebeu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ebeu; }
    }
    /* 00402ebe mov mov.d eax, [eax + 0xc] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 00402ec1 mov mov.d ecx, [esp + 0x64] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x64u;
    r_ecx = (MX32(_ea));
    }
    /* 00402ec5 add add esp, 4 */
    r_esp += 0x4u;
    /* 00402ec8 cmp cmp.d eax, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    { u32 _a = (r_eax), _b = (MX32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402ecb je je +0x3f */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402f0c;
    /* 00402ecd mov mov.d [esp + 0x100], 2 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x100u;
    MX32(_ea) = (0x2u);
    }
    /* 00402ed8 mov mov.d edx, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_edx = (MX32(_ea));
    }
    /* 00402edb mov mov.d [esp + 0x118], edx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x118u;
    MX32(_ea) = (r_edx);
    }
    /* 00402ee2 mov mov.d [esp + 0x134], 0x13 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x134u;
    MX32(_ea) = (0x13u);
    }
    /* 00402eed mov mov.d eax, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 00402ef0 mov mov.d [esp + 0x14c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14cu;
    MX32(_ea) = (r_eax);
    }
    /* 00402ef7 mov mov.d [esp + 0x168], 0x11 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x168u;
    MX32(_ea) = (0x11u);
    }
    /* 00402f02 mov mov.d ecx, [ecx + 0xc] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 00402f05 mov mov.d [esp + 0x180], ecx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x180u;
    MX32(_ea) = (r_ecx);
    }
L_00402f0c:
    /* 00402f0c mov mov.d edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (MX32(_ea));
    }
    /* 00402f10 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402f11 lea lea eax, [esp + 0x37c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x37cu;
    r_eax = (_ea);
    }
    /* 00402f18 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402f19 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402f1b call call.d [0x4052a4] */
    { u32 _ea = (0x4052a4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f21u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f21u; }
    }
    /* 00402f21 lea lea ecx, [esp + 0xcc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xccu;
    r_ecx = (_ea);
    }
    /* 00402f28 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402f29 lea lea edx, [esp + 0x348] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x348u;
    r_edx = (_ea);
    }
    /* 00402f30 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402f31 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00402f33 call call.d [0x4052a8] */
    { u32 _ea = (0x4052a8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f39u;
    { enum { x_sm_ = 0x6, x_fm_ = 0xc }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f39u; }
    }
L_00402f39:
    /* 00402f39 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00402f3b lea lea ecx, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_ecx = (_ea);
    }
    /* 00402f3f mov mov.d [esp + 0x44], 0x405910 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x44u;
    MX32(_ea) = (0x405910u);
    }
    /* 00402f47 call call -0x143c */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f4cu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALLRDK(0x401b10u, xd_00401b10, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 00402f4c add add esp, 4 */
    r_esp += 0x4u;
    /* 00402f4f cmp cmp.d [esp + 0x18], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    { u32 _a = (MX32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402f53 je je +0x16 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00402f6b;
    /* 00402f55 lea lea eax, [esp + 0x3a8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3a8u;
    r_eax = (_ea);
    }
    /* 00402f5c push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402f5d call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f63u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f63u; }
    }
    /* 00402f63 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402f65 call call.d [0x4052ac] */
    { u32 _ea = (0x4052acu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f6bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f6bu; }
    }
L_00402f6b:
    /* 00402f6b mov mov.d ecx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_ecx = (MX32(_ea));
    }
    /* 00402f6f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402f70 call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f76u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f76u; }
    }
    /* 00402f76 add add esp, 4 */
    r_esp += 0x4u;
    /* 00402f79 call call.d [0x405244] */
    { u32 _ea = (0x405244u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f7fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f7fu; }
    }
    /* 00402f7f mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402f81 call call.d [0x4052b0] */
    { u32 _ea = (0x4052b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402f87u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402f87u; }
    }
    /* 00402f87 mov mov.d edx, [esp + 0x48] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    r_edx = (MX32(_ea));
    }
    /* 00402f8b mov mov.d edi, [0x40523c] */
    { u32 _ea = (0x40523cu);
    r_edi = (M32(_ea));
    }
    /* 00402f91 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402f92 lea lea eax, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_eax = (_ea);
    }
    /* 00402f96 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402f97 mov mov.d [esp + 0x34], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402f9b mov mov.d [esp + 0x38], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    MX32(_ea) = (r_ebx);
    }
    /* 00402f9f mov mov.d [esp + 0x1c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00402fa3 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402fa5u;
    { enum { x_sm_ = 0x45, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402fa5u; }
    /* 00402fa5 add add esp, 8 */
    r_esp += 0x8u;
    /* 00402fa8 cmp cmp.d [esp + 0x14], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    { u32 _a = (MX32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00402fac je je +0x36b */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040331d;
    /* 00402fb2 lea lea ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (_ea);
    }
    /* 00402fb6 call call -0x1bbb */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402fbbu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALLDK(0x401400u, xf_00401400, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402fbbu; }
    /* 00402fbb mov mov.d ecx, [esp + 0x44] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x44u;
    r_ecx = (MX32(_ea));
    }
    /* 00402fbf push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00402fc0 lea lea edx, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_edx = (_ea);
    }
    /* 00402fc4 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00402fc5 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402fc7u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x8 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402fc7u; }
    /* 00402fc7 mov mov.d eax, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_eax = (MX32(_ea));
    }
    /* 00402fcb add add esp, 8 */
    r_esp += 0x8u;
    /* 00402fce cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00402fd0 je je +0xa9 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040307f;
    /* 00402fd6 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402fd7 lea lea eax, [esp + 0x350] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x350u;
    r_eax = (_ea);
    }
    /* 00402fde push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00402fdf call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402fe5u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402fe5u; }
    }
    /* 00402fe5 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00402fe7 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402fedu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402fedu; }
    }
    /* 00402fed push push 0x405934 */
    r_esp -= 4; MX32(r_esp) = (0x405934u);
    /* 00402ff2 lea lea ecx, [esp + 0x78] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x78u;
    r_ecx = (_ea);
    }
    /* 00402ff6 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x402ff8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x402ff8u; }
    /* 00402ff8 push push 0x405940 */
    r_esp -= 4; MX32(r_esp) = (0x405940u);
    /* 00402ffd lea lea ecx, [esp + 0xa0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa0u;
    r_ecx = (_ea);
    }
    /* 00403004 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403006u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403006u; }
    /* 00403006 mov mov.d ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (MX32(_ea));
    }
    /* 0040300a lea lea edx, [esp + 0x74] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x74u;
    r_edx = (_ea);
    }
    /* 0040300e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040300f lea lea eax, [esp + 0xa0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa0u;
    r_eax = (_ea);
    }
    /* 00403016 mov mov.d [esp + 0x14], ecx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_ecx);
    }
    /* 0040301a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040301b lea lea ecx, [esp + 0x378] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x378u;
    r_ecx = (_ea);
    }
    /* 00403022 call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403028u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403028u; }
    }
    /* 00403028 mov mov edi, eax */
    r_edi = (r_eax);
    /* 0040302a call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403030u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x4b }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403030u; }
    }
    /* 00403030 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403031 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403032 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403033 mov mov ecx, esp */
    r_ecx = (r_esp);
    /* 00403035 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403036 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403037 mov mov.d [esp + 0x3c], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    MX32(_ea) = (r_eax);
    }
    /* 0040303b call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403041u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403041u; }
    }
    /* 00403041 mov mov.d edx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_edx = (MX32(_ea));
    }
    /* 00403045 mov mov.d ecx, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_ecx = (MX32(_ea));
    }
    /* 00403049 add add esp, 8 */
    r_esp += 0x8u;
    /* 0040304c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040304d lea lea eax, [esp + 0x394] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x394u;
    r_eax = (_ea);
    }
    /* 00403054 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403055 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40305bu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40305bu; }
    }
    /* 0040305b lea lea ecx, [esp + 0x370] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x370u;
    r_ecx = (_ea);
    }
    /* 00403062 call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403068u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403068u; }
    }
    /* 00403068 lea lea ecx, [esp + 0x9c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x9cu;
    r_ecx = (_ea);
    }
    /* 0040306f call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403075u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403075u; }
    }
    /* 00403075 lea lea ecx, [esp + 0x74] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x74u;
    r_ecx = (_ea);
    }
    /* 00403079 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40307fu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40307fu; }
    }
L_0040307f:
    /* 0040307f mov mov.d ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 00403083 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403084 lea lea edx, [esp + 0x358] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x358u;
    r_edx = (_ea);
    }
    /* 0040308b push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040308c call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403092u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403092u; }
    }
    /* 00403092 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00403094 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40309au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40309au; }
    }
    /* 0040309a push push 0x40594c */
    r_esp -= 4; MX32(r_esp) = (0x40594cu);
    /* 0040309f lea lea ecx, [esp + 0x90] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x90u;
    r_ecx = (_ea);
    }
    /* 004030a6 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4030a8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4030a8u; }
    /* 004030a8 push push 0x405958 */
    r_esp -= 4; MX32(r_esp) = (0x405958u);
    /* 004030ad lea lea ecx, [esp + 0x8c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8cu;
    r_ecx = (_ea);
    }
    /* 004030b4 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4030b6u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4030b6u; }
    /* 004030b6 mov mov.d eax, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 004030ba lea lea ecx, [esp + 0x8c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8cu;
    r_ecx = (_ea);
    }
    /* 004030c1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004030c2 lea lea edx, [esp + 0x8c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8cu;
    r_edx = (_ea);
    }
    /* 004030c9 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004030ca lea lea ecx, [esp + 0x384] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x384u;
    r_ecx = (_ea);
    }
    /* 004030d1 mov mov.d [esp + 0x18], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_eax);
    }
    /* 004030d5 call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4030dbu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4030dbu; }
    }
    /* 004030db mov mov edi, eax */
    r_edi = (r_eax);
    /* 004030dd call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4030e3u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x4b }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4030e3u; }
    }
    /* 004030e3 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004030e4 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004030e5 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004030e6 mov mov.d [esp + 0x34], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    MX32(_ea) = (r_eax);
    }
    /* 004030ea mov mov eax, esp */
    r_eax = (r_esp);
    /* 004030ec push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004030ed push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004030ee call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4030f4u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4030f4u; }
    }
    /* 004030f4 mov mov.d ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (MX32(_ea));
    }
    /* 004030f8 add add esp, 8 */
    r_esp += 0x8u;
    /* 004030fb push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004030fc mov mov.d ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (MX32(_ea));
    }
    /* 00403100 lea lea edx, [esp + 0x3b0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3b0u;
    r_edx = (_ea);
    }
    /* 00403107 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403108 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40310eu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40310eu; }
    }
    /* 0040310e lea lea ecx, [esp + 0x37c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x37cu;
    r_ecx = (_ea);
    }
    /* 00403115 call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40311bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40311bu; }
    }
    /* 0040311b lea lea ecx, [esp + 0x88] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x88u;
    r_ecx = (_ea);
    }
    /* 00403122 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403128u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403128u; }
    }
    /* 00403128 lea lea ecx, [esp + 0x8c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8cu;
    r_ecx = (_ea);
    }
    /* 0040312f call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403135u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403135u; }
    }
    /* 00403135 mov mov.d eax, [esp + 0x50] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x50u;
    r_eax = (MX32(_ea));
    }
    /* 00403139 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040313a lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 0040313e push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040313f call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403145u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x48 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403145u; }
    }
    /* 00403145 mov mov.d eax, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_eax = (MX32(_ea));
    }
    /* 00403149 add add esp, 8 */
    r_esp += 0x8u;
    /* 0040314c cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040314e je je +0xb2 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403206;
    /* 00403154 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403155 lea lea edx, [esp + 0x310] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x310u;
    r_edx = (_ea);
    }
    /* 0040315c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040315d call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403163u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403163u; }
    }
    /* 00403163 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00403165 call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40316bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40316bu; }
    }
    /* 0040316b push push 0x405964 */
    r_esp -= 4; MX32(r_esp) = (0x405964u);
    /* 00403170 lea lea ecx, [esp + 0x9c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x9cu;
    r_ecx = (_ea);
    }
    /* 00403177 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403179u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403179u; }
    /* 00403179 push push 0x405970 */
    r_esp -= 4; MX32(r_esp) = (0x405970u);
    /* 0040317e lea lea ecx, [esp + 0xa4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa4u;
    r_ecx = (_ea);
    }
    /* 00403185 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403187u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403187u; }
    /* 00403187 mov mov.d eax, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_eax = (MX32(_ea));
    }
    /* 0040318b lea lea ecx, [esp + 0x98] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x98u;
    r_ecx = (_ea);
    }
    /* 00403192 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403193 lea lea edx, [esp + 0xa4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa4u;
    r_edx = (_ea);
    }
    /* 0040319a push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040319b lea lea ecx, [esp + 0x390] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x390u;
    r_ecx = (_ea);
    }
    /* 004031a2 mov mov.d [esp + 0x18], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (r_eax);
    }
    /* 004031a6 call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031acu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031acu; }
    }
    /* 004031ac mov mov edi, eax */
    r_edi = (r_eax);
    /* 004031ae call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031b4u;
    { enum { x_sm_ = 0x40, x_fm_ = 0x4b }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031b4u; }
    }
    /* 004031b4 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004031b5 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004031b6 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004031b7 mov mov.d [esp + 0x34], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    MX32(_ea) = (r_eax);
    }
    /* 004031bb mov mov eax, esp */
    r_eax = (r_esp);
    /* 004031bd push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004031be push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004031bf call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031c5u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031c5u; }
    }
    /* 004031c5 mov mov.d ecx, [esp + 0x24] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    r_ecx = (MX32(_ea));
    }
    /* 004031c9 add add esp, 8 */
    r_esp += 0x8u;
    /* 004031cc push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004031cd mov mov.d ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (MX32(_ea));
    }
    /* 004031d1 lea lea edx, [esp + 0x320] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x320u;
    r_edx = (_ea);
    }
    /* 004031d8 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004031d9 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031dfu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031dfu; }
    }
    /* 004031df lea lea ecx, [esp + 0x388] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x388u;
    r_ecx = (_ea);
    }
    /* 004031e6 call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031ecu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031ecu; }
    }
    /* 004031ec lea lea ecx, [esp + 0xa0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa0u;
    r_ecx = (_ea);
    }
    /* 004031f3 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4031f9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4031f9u; }
    }
    /* 004031f9 lea lea ecx, [esp + 0x98] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x98u;
    r_ecx = (_ea);
    }
    /* 00403200 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403206u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403206u; }
    }
L_00403206:
    /* 00403206 mov mov.d ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 0040320a xor xor edi, edi */
    { u32 _a = (r_edi), _b = (r_edi), _r = (_a ^ _b);
      r_edi = (_r);
    }
    /* 0040320c call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403212u;
    { enum { x_sm_ = 0x43, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403212u; }
    }
    /* 00403212 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403214 jbe jbe +0xe2 */
    if (((u32)cc_r == 0)) goto L_004032fc;
    /* 0040321a lea lea ebx, [ebx] */
    { u32 _ea = (r_ebx);
    r_ebx = (_ea);
    }
L_00403220:
    /* 00403220 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403221 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403222 lea lea eax, [esp + 0x3c4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3c4u;
    r_eax = (_ea);
    }
    /* 00403229 push push 0x40597c */
    r_esp -= 4; MX32(r_esp) = (0x40597cu);
    /* 0040322e push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040322f call call.d [0x4050c4] */
    { u32 _ea = (0x4050c4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403235u;
    { enum { x_sm_ = 0x9, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403235u; }
    }
    /* 00403235 add add esp, 0x10 */
    r_esp += 0x10u;
    /* 00403238 lea lea ecx, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_ecx = (_ea);
    }
    /* 0040323f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403240 lea lea ecx, [esp + 0xb4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb4u;
    r_ecx = (_ea);
    }
    /* 00403247 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403249u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403249u; }
    /* 00403249 push push 0x40598c */
    r_esp -= 4; MX32(r_esp) = (0x40598cu);
    /* 0040324e lea lea ecx, [esp + 0xac] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xacu;
    r_ecx = (_ea);
    }
    /* 00403255 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403257u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403257u; }
    /* 00403257 lea lea edx, [esp + 0xb0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb0u;
    r_edx = (_ea);
    }
    /* 0040325e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040325f lea lea eax, [esp + 0xac] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xacu;
    r_eax = (_ea);
    }
    /* 00403266 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403267 lea lea ecx, [esp + 0xcc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xccu;
    r_ecx = (_ea);
    }
    /* 0040326e call call.d [0x40527c] */
    { u32 _ea = (0x40527cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403274u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403274u; }
    }
    /* 00403274 lea lea ecx, [esp + 0xa8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xa8u;
    r_ecx = (_ea);
    }
    /* 0040327b call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403281u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403281u; }
    }
    /* 00403281 lea lea ecx, [esp + 0xb0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb0u;
    r_ecx = (_ea);
    }
    /* 00403288 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40328eu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40328eu; }
    }
    /* 0040328e call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403294u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403294u; }
    }
    /* 00403294 push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 00403296 lea lea ecx, [esp + 0xc8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xc8u;
    r_ecx = (_ea);
    }
    /* 0040329d push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040329e mov mov edx, ecx */
    r_edx = (r_ecx);
    /* 004032a0 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004032a1 lea lea eax, [esp + 0x324] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x324u;
    r_eax = (_ea);
    }
    /* 004032a8 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004032a9 call call.d [0x405274] */
    { u32 _ea = (0x405274u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032afu;
    { enum { x_sm_ = 0x7, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032afu; }
    }
    /* 004032af mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004032b1 add add esp, 4 */
    r_esp += 0x4u;
    /* 004032b4 mov mov ecx, esp */
    r_ecx = (r_esp);
    /* 004032b6 mov mov.d [ecx], edx */
    { u32 _ea = (r_ecx);
    M32(_ea) = (r_edx);
    }
    /* 004032b8 mov mov.d ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (MX32(_ea));
    }
    /* 004032bc push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004032bd call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032c3u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032c3u; }
    }
    /* 004032c3 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004032c4 lea lea eax, [esp + 0x330] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x330u;
    r_eax = (_ea);
    }
    /* 004032cb push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004032cc call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032d2u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032d2u; }
    }
    /* 004032d2 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004032d4 call call.d [0x405270] */
    { u32 _ea = (0x405270u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032dau;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032dau; }
    }
    /* 004032da lea lea ecx, [esp + 0xc4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xc4u;
    r_ecx = (_ea);
    }
    /* 004032e1 call call.d [0x405264] */
    { u32 _ea = (0x405264u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032e7u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032e7u; }
    }
    /* 004032e7 mov mov.d ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 004032eb add add edi, 1 */
    { u32 _a = (r_edi), _b = (0x1u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 004032ee call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4032f4u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x49 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4032f4u; }
    }
    /* 004032f4 cmp cmp edi, eax */
    { u32 _a = (r_edi), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004032f6 jb jb -0xdc */
    if (((u32)cc_a < (u32)cc_b)) goto L_00403220;
L_004032fc:
    /* 004032fc mov mov.d edi, [0x40523c] */
    { u32 _ea = (0x40523cu);
    r_edi = (M32(_ea));
    }
    /* 00403302 lea lea ecx, [esp + 0x48] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    r_ecx = (_ea);
    }
    /* 00403306 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403307 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403308 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40330au;
    { enum { x_sm_ = 0x42, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40330au; }
    /* 0040330a lea lea edx, [esp + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4cu;
    r_edx = (_ea);
    }
    /* 0040330e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040330f push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403310 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403312u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403312u; }
    /* 00403312 lea lea eax, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_eax = (_ea);
    }
    /* 00403316 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403317 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403318 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40331au;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40331au; }
    /* 0040331a add add esp, 0x18 */
    r_esp += 0x18u;
L_0040331d:
    /* 0040331d mov mov.d ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (MX32(_ea));
    }
    /* 00403321 mov mov.d [esp + 0x60], ecx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    MX32(_ea) = (r_ecx);
    }
    /* 00403325 call call.d [0x4052e8] */
    { u32 _ea = (0x4052e8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40332bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40332bu; }
    }
    /* 0040332b mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 0040332d push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040332e call call.d [0x405208] */
    { u32 _ea = (0x405208u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403334u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x7d }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403334u; }
    }
    /* 00403334 mov mov.d [esp + 0x68], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x68u;
    MX32(_ea) = (r_eax);
    }
    /* 00403338 lea lea eax, [esp + 0x3c0] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3c0u;
    r_eax = (_ea);
    }
    /* 0040333f add add esp, 4 */
    r_esp += 0x4u;
    /* 00403342 mov mov.d [esp + 0x5c], 0x405998 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x5cu;
    MX32(_ea) = (0x405998u);
    }
    /* 0040334a mov mov.d [esp + 0x40], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x40u;
    MX32(_ea) = (r_eax);
    }
    /* 0040334e mov mov edi, edi */
    r_edi = (r_edi);
L_00403350:
    /* 00403350 mov mov.d ecx, [esp + 0x58] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    r_ecx = (MX32(_ea));
    }
    /* 00403354 cmp cmp ecx, ebx */
    { u32 _a = (r_ecx), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403356 je je +0x4a */
    if (((u32)cc_a == (u32)cc_b)) goto L_004033a2;
    /* 00403358 mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 0040335a mov mov.d eax, [edx + 0x6c] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x6cu;
    r_eax = (MX32(_ea));
    }
    /* 0040335d call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40335fu;
    { enum { x_sm_ = 0x57, x_fm_ = 0x6f }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40335fu; }
    /* 0040335f test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403361 jne jne +0xfb */
    if (((u8)cc_r != 0)) goto L_00403462;
    /* 00403367 mov mov.d ecx, [esp + 0x58] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    r_ecx = (MX32(_ea));
    }
    /* 0040336b push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 0040336c lea lea edx, [esp + 0x32c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x32cu;
    r_edx = (_ea);
    }
    /* 00403373 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403374 call call.d [0x405260] */
    { u32 _ea = (0x405260u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40337au;
    { enum { x_sm_ = 0x6, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40337au; }
    }
    /* 0040337a lea lea eax, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_eax = (_ea);
    }
    /* 0040337e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040337f push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403380 call call.d [0x40523c] */
    { u32 _ea = (0x40523cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403386u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403386u; }
    }
    /* 00403386 add add esp, 0x10 */
    r_esp += 0x10u;
    /* 00403389 lea lea ecx, [esp + 0x38] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x38u;
    r_ecx = (_ea);
    }
    /* 0040338d call call -0x1f92 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403392u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x69 }; XCALLDK(0x401400u, xf_00401400, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403392u; }
    /* 00403392 mov mov.d ecx, [0x40502c] */
    { u32 _ea = (0x40502cu);
    r_ecx = (M32(_ea));
    }
    /* 00403398 mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 0040339a mov mov.d [edx + 0x8], esi */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x8u;
    MX32(_ea) = (r_esi);
    }
    /* 0040339d jmp jmp +0xc0 */
    goto L_00403462;
L_004033a2:
    /* 004033a2 mov mov.d eax, [0x40502c] */
    { u32 _ea = (0x40502cu);
    r_eax = (M32(_ea));
    }
    /* 004033a7 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 004033a9 mov mov.d edi, [ecx + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x8u;
    r_edi = (MX32(_ea));
    }
    /* 004033ac cmp cmp edi, ebx */
    { u32 _a = (r_edi), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033ae je je +0xae */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403462;
    /* 004033b4 cmp cmp edi, esi */
    { u32 _a = (r_edi), _b = (r_esi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033b6 je je +0xa6 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403462;
    /* 004033bc movzx movzx.w eax, [edi] */
    { u32 _ea = (r_edi);
    r_eax = (M16(_ea));
    }
    /* 004033bf cmp cmp ax, 0x20 */
    { u32 _a = ((r_eax & 0xffffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033c3 lea lea ebp, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_ebp = (_ea);
    }
    /* 004033ca ja ja +0x16 */
    if (((u16)cc_a > (u16)cc_b)) goto L_004033e2;
    /* 004033cc lea lea esp, [esp] */
    { u32 _ea = (r_esp);
    r_esp = (_ea);
    }
L_004033d0:
    /* 004033d0 cmp cmp ax, bx */
    { u32 _a = ((r_eax & 0xffffu)), _b = ((r_ebx & 0xffffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033d3 je je +0xd */
    if (((u16)cc_a == (u16)cc_b)) goto L_004033e2;
    /* 004033d5 movzx movzx.w eax, [edi + 0x2] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x2u;
    r_eax = (MX16(_ea));
    }
    /* 004033d9 add add edi, 2 */
    { u32 _a = (r_edi), _b = (0x2u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 004033dc cmp cmp ax, 0x20 */
    { u32 _a = ((r_eax & 0xffffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033e0 jbe jbe -0x12 */
    if (((u16)cc_a <= (u16)cc_b)) goto L_004033d0;
L_004033e2:
    /* 004033e2 mov mov.b al, [edi] */
    { u32 _ea = (r_edi);
    SET8L(r_eax, M8(_ea));
    }
    /* 004033e4 add add edi, 2 */
    { u32 _a = (r_edi), _b = (0x2u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 004033e7 cmp cmp al, bl */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033e9 je je +0x20 */
    if (((u8)cc_a == (u8)cc_b)) goto L_0040340b;
    /* 004033eb jmp jmp +0x3 */
    goto L_004033f0;
L_004033f0:
    /* 004033f0 mov mov dl, al */
    SET8L(r_edx, (r_eax & 0xffu));
    /* 004033f2 sub sub dl, 0x61 */
    { u32 _a = ((r_edx & 0xffu)), _b = (0x61u), _r = (_a - _b);
      SET8L(r_edx, _r);
    }
    /* 004033f5 cmp cmp dl, 0x19 */
    { u32 _a = ((r_edx & 0xffu)), _b = (0x19u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004033f8 ja ja +0x2 */
    if (((u8)cc_a > (u8)cc_b)) goto L_004033fc;
    /* 004033fa add add al, -0x20 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0xffffffe0u), _r = (_a + _b);
      SET8L(r_eax, _r);
    }
L_004033fc:
    /* 004033fc mov mov.b [ebp], al */
    { u32 _ea = (r_ebp);
    M8(_ea) = ((r_eax & 0xffu));
    }
    /* 004033ff mov mov.b al, [edi] */
    { u32 _ea = (r_edi);
    SET8L(r_eax, M8(_ea));
    }
    /* 00403401 add add ebp, 1 */
    { u32 _a = (r_ebp), _b = (0x1u), _r = (_a + _b);
      r_ebp = (_r);
    }
    /* 00403404 add add edi, 2 */
    { u32 _a = (r_edi), _b = (0x2u), _r = (_a + _b);
      r_edi = (_r);
    }
    /* 00403407 cmp cmp al, bl */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403409 jne jne -0x1b */
    if (((u8)cc_a != (u8)cc_b)) goto L_004033f0;
L_0040340b:
    /* 0040340b lea lea eax, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_eax = (_ea);
    }
    /* 00403412 cmp cmp ebp, eax */
    { u32 _a = (r_ebp), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403414 mov mov.b [ebp], bl */
    { u32 _ea = (r_ebp);
    M8(_ea) = ((r_ebx & 0xffu));
    }
    /* 00403417 je je +0x15 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040342e;
    /* 00403419 sub sub ebp, 1 */
    { u32 _a = (r_ebp), _b = (0x1u), _r = (_a - _b);
      r_ebp = (_r);
    }
    /* 0040341c cmp cmp.b [ebp], 0x20 */
    { u32 _ea = (r_ebp);
    { u32 _a = (M8(_ea)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403420 jg jg +0xc */
    if (((s8)cc_a > (s8)cc_b)) goto L_0040342e;
L_00403422:
    /* 00403422 mov mov.b [ebp], bl */
    { u32 _ea = (r_ebp);
    M8(_ea) = ((r_ebx & 0xffu));
    }
    /* 00403425 sub sub ebp, 1 */
    { u32 _a = (r_ebp), _b = (0x1u), _r = (_a - _b);
      r_ebp = (_r);
    }
    /* 00403428 cmp cmp.b [ebp], 0x20 */
    { u32 _ea = (r_ebp);
    { u32 _a = (M8(_ea)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040342c jle jle -0xc */
    if (((s8)cc_a <= (s8)cc_b)) goto L_00403422;
L_0040342e:
    /* 0040342e lea lea ecx, [esp + 0x3bc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3bcu;
    r_ecx = (_ea);
    }
    /* 00403435 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403436 push push 0x40599c */
    r_esp -= 4; MX32(r_esp) = (0x40599cu);
    /* 0040343b call call.d [0x4052b4] */
    { u32 _ea = (0x4052b4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403441u;
    { enum { x_sm_ = 0x57, x_fm_ = 0x6f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403441u; }
    }
    /* 00403441 add add esp, 8 */
    r_esp += 0x8u;
    /* 00403444 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403446 je je +0xf */
    if (((u32)cc_r == 0)) goto L_00403457;
    /* 00403448 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403449 lea lea ecx, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_ecx = (_ea);
    }
    /* 0040344d call call -0x1942 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403452u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x6f }; XCALLRDK(0x401b10u, xd_00401b10, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 00403452 add add esp, 4 */
    r_esp += 0x4u;
    /* 00403455 jmp jmp +0xb */
    goto L_00403462;
L_00403457:
    /* 00403457 mov mov.d edx, [0x40502c] */
    { u32 _ea = (0x40502cu);
    r_edx = (M32(_ea));
    }
    /* 0040345d mov mov.d eax, [edx] */
    { u32 _ea = (r_edx);
    r_eax = (M32(_ea));
    }
    /* 0040345f mov mov.d [eax + 0x8], esi */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x8u;
    MX32(_ea) = (r_esi);
    }
L_00403462:
    /* 00403462 cmp cmp.d [0x40a02c], ebx */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403468 mov mov.d ebp, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_ebp = (u32)(MX32(_ea));
    }
    /* 0040346c jne jne +0x5b */
    if (((u32)cc_a != (u32)cc_b)) goto L_004034c9;
    /* 0040346e mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00403470 call call.d [0x405370] */
    { u32 _ea = (0x405370u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403476u;
    { enum { x_sm_ = 0x57, x_fm_ = 0x1a }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403476u; }
    }
    /* 00403476 cmp cmp.d [0x40a024], ebx */
    { u32 _ea = (0x40a024u);
    { u32 _a = (M32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040347c mov mov.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (0x1u);
    }
    /* 00403486 jne jne +0x33 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004034bb;
    /* 00403488 mov mov.d [0x40a024], ebp */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_ebp);
    }
    /* 0040348e call call.d [0x405144] */
    { u32 _ea = (0x405144u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403494u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403494u; }
    }
    /* 00403494 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00403496 call call.d [0x405148] */
    { u32 _ea = (0x405148u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40349cu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40349cu; }
    }
    /* 0040349c mov mov.d ecx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_ecx = (M32(_ea));
    }
    /* 004034a2 cmp cmp.b [ecx], bl */
    { u32 _ea = (r_ecx);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004034a4 jne jne +0xf */
    if (((u8)cc_a != (u8)cc_b)) goto L_004034b5;
    /* 004034a6 call call.d [0x4053b0] */
    { u32 _ea = (0x4053b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034acu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034acu; }
    }
    /* 004034ac mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 004034ae mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004034b0 mov mov.d eax, [edx + 0x60] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 004034b3 call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034b5u;
    { enum { x_sm_ = 0x7, x_fm_ = 0xa }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034b5u; }
L_004034b5:
    /* 004034b5 mov mov.d [0x40a024], ebx */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_ebx);
    }
L_004034bb:
    /* 004034bb call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034c1u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034c1u; }
    }
    /* 004034c1 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004034c3 call call.d [0x405230] */
    { u32 _ea = (0x405230u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034c9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034c9u; }
    }
L_004034c9:
    /* 004034c9 cmp cmp.d [0x40a02c], 1 */
    { u32 _ea = (0x40a02cu);
    { u32 _a = (M32(_ea)), _b = (0x1u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004034d0 jne jne +0x73 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403545;
    /* 004034d2 call call.d [0x405024] */
    { u32 _ea = (0x405024u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034d8u;
    { enum { x_sm_ = 0x57, x_fm_ = 0x18 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034d8u; }
    }
    /* 004034d8 mov mov.d ecx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_ecx = (M32(_ea));
    }
    /* 004034de cmp cmp.b [ecx], bl */
    { u32 _ea = (r_ecx);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004034e0 jne jne +0x8 */
    if (((u8)cc_a != (u8)cc_b)) goto L_004034ea;
    /* 004034e2 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 004034e4 call call.d [0x405374] */
    { u32 _ea = (0x405374u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034eau;
    { enum { x_sm_ = 0x2, x_fm_ = 0x2 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034eau; }
    }
L_004034ea:
    /* 004034ea call call.d [0x40503c] */
    { u32 _ea = (0x40503cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034f0u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034f0u; }
    }
    /* 004034f0 call call.d [0x405030] */
    { u32 _ea = (0x405030u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4034f6u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1c }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4034f6u; }
    }
    /* 004034f6 cmp cmp.d [0x40a024], ebx */
    { u32 _ea = (0x40a024u);
    { u32 _a = (M32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004034fc mov mov.d [0x40a02c], ebx */
    { u32 _ea = (0x40a02cu);
    M32(_ea) = (r_ebx);
    }
    /* 00403502 jne jne +0x33 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403537;
    /* 00403504 mov mov.d [0x40a024], ebp */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_ebp);
    }
    /* 0040350a call call.d [0x405144] */
    { u32 _ea = (0x405144u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403510u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403510u; }
    }
    /* 00403510 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00403512 call call.d [0x405148] */
    { u32 _ea = (0x405148u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403518u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403518u; }
    }
    /* 00403518 mov mov.d edx, [0x405034] */
    { u32 _ea = (0x405034u);
    r_edx = (M32(_ea));
    }
    /* 0040351e cmp cmp.b [edx], bl */
    { u32 _ea = (r_edx);
    { u32 _a = (M8(_ea)), _b = ((r_ebx & 0xffu)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403520 jne jne +0xf */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403531;
    /* 00403522 call call.d [0x4053b0] */
    { u32 _ea = (0x4053b0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403528u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403528u; }
    }
    /* 00403528 mov mov.d edx, [eax] */
    { u32 _ea = (r_eax);
    r_edx = (M32(_ea));
    }
    /* 0040352a mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040352c mov mov.d eax, [edx + 0x60] */
    { XEA_T _ea = (XEA_T)(r_edx) + 0x60u;
    r_eax = (MX32(_ea));
    }
    /* 0040352f call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403531u;
    { enum { x_sm_ = 0x7, x_fm_ = 0xc }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403531u; }
L_00403531:
    /* 00403531 mov mov.d [0x40a024], ebx */
    { u32 _ea = (0x40a024u);
    M32(_ea) = (r_ebx);
    }
L_00403537:
    /* 00403537 call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40353du;
    { enum { x_sm_ = 0x4, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40353du; }
    }
    /* 0040353d mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040353f call call.d [0x405230] */
    { u32 _ea = (0x405230u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403545u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403545u; }
    }
L_00403545:
    /* 00403545 cmp cmp.d [0x40a020], 2 */
    { u32 _ea = (0x40a020u);
    { u32 _a = (M32(_ea)), _b = (0x2u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040354c jne jne +0x39 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403587;
    /* 0040354e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040354f mov mov.b [esp + 0x76], bl */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x76u;
    MX8(_ea) = ((r_ebx & 0xffu));
    }
    /* 00403553 call call.d [0x405020] */
    { u32 _ea = (0x405020u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403559u;
    { enum { x_sm_ = 0x57, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403559u; }
    }
    /* 00403559 mov mov edi, eax */
    r_edi = (r_eax);
    /* 0040355b add add esp, 4 */
    r_esp += 0x4u;
    /* 0040355e push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040355f mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 00403561 mov mov.b [edi + 0x8], 1 */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x8u;
    MX8(_ea) = (0x1u);
    }
    /* 00403565 call call.d [0x40537c] */
    { u32 _ea = (0x40537cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40356bu;
    { enum { x_sm_ = 0x42, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40356bu; }
    }
    /* 0040356b mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040356d call call.d [0x405378] */
    { u32 _ea = (0x405378u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403573u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403573u; }
    }
    /* 00403573 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403574 mov mov.d [0x40a020], 1 */
    { u32 _ea = (0x40a020u);
    M32(_ea) = (0x1u);
    }
    /* 0040357e call call.d [0x405238] */
    { u32 _ea = (0x405238u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403584u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x79 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403584u; }
    }
    /* 00403584 add add esp, 4 */
    r_esp += 0x4u;
L_00403587:
    /* 00403587 cmp cmp.d [0x40a020], 3 */
    { u32 _ea = (0x40a020u);
    { u32 _a = (M32(_ea)), _b = (0x3u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040358e jne jne +0xa */
    if (((u32)cc_a != (u32)cc_b)) goto L_0040359a;
    /* 00403590 mov mov.d [0x40a020], 2 */
    { u32 _ea = (0x40a020u);
    M32(_ea) = (0x2u);
    }
L_0040359a:
    /* 0040359a mov mov.d ecx, [0x405038] */
    { u32 _ea = (0x405038u);
    r_ecx = (M32(_ea));
    }
    /* 004035a0 mov mov.d edx, [ecx] */
    { u32 _ea = (r_ecx);
    r_edx = (M32(_ea));
    }
    /* 004035a2 test test edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004035a4 je je -0x25a */
    if (((u32)cc_r == 0)) goto L_00403350;
    /* 004035aa mov mov.d ecx, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_ecx = (MX32(_ea));
    }
    /* 004035ae call call.d [0x405390] */
    { u32 _ea = (0x405390u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035b4u;
    { enum { x_sm_ = 0x57, x_fm_ = 0xc }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035b4u; }
    }
    /* 004035b4 mov mov.d ecx, [esp + 0x58] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    r_ecx = (MX32(_ea));
    }
    /* 004035b8 cmp cmp ecx, ebx */
    { u32 _a = (r_ecx), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004035ba je je +0x5a */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403616;
    /* 004035bc mov mov.d edi, [0x4052b8] */
    { u32 _ea = (0x4052b8u);
    r_edi = (M32(_ea));
    }
    /* 004035c2 mov mov.d ebp, [0x4052bc] */
    { u32 _ea = (0x4052bcu);
    r_ebp = (u32)(M32(_ea));
    }
L_004035c8:
    /* 004035c8 mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 004035ca mov mov.d edx, [eax + 0x6c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x6cu;
    r_edx = (MX32(_ea));
    }
    /* 004035cd call call edx */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035cfu;
    { enum { x_sm_ = 0x57, x_fm_ = 0x1 }; XCALL(r_edx); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035cfu; }
    /* 004035cf test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004035d1 je je +0x161 */
    if (((u8)cc_r == 0)) goto L_00403738;
    /* 004035d7 lea lea eax, [esp + 0x330] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x330u;
    r_eax = (_ea);
    }
    /* 004035de push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004035df call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035e5u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x41 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035e5u; }
    }
    /* 004035e5 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004035e7 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035e9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035e9u; }
    /* 004035e9 call call.d [0x405234] */
    { u32 _ea = (0x405234u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035efu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035efu; }
    }
    /* 004035ef mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004035f1 call call.d [0x405230] */
    { u32 _ea = (0x405230u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4035f7u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x12 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4035f7u; }
    }
    /* 004035f7 fld fld.d [0x405a48] */
    { u32 _ea = (0x405a48u);
    f0 = (double)f32_of(0x3dcccccdu);
    }
    /* 004035fd push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004035fe lea lea ecx, [esp + 0x33c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x33cu;
    r_ecx = (_ea);
    }
    /* 00403605 fstp fstp.d [esp] */
    { u32 _ea = (r_esp);
    MF32(_ea) = (float)f0;
    }
    /* 00403608 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403609 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40360bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x5c }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40360bu; }
    /* 0040360b mov mov.d ecx, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_ecx = (MX32(_ea));
    }
    /* 0040360f add add esp, 8 */
    r_esp += 0x8u;
    /* 00403612 cmp cmp ecx, ebx */
    { u32 _a = (r_ecx), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403614 jne jne -0x4e */
    if (((u32)cc_a != (u32)cc_b)) goto L_004035c8;
L_00403616:
    /* 00403616 mov mov.d edi, [0x40523c] */
    { u32 _ea = (0x40523cu);
    r_edi = (M32(_ea));
    }
L_0040361c:
    /* 0040361c push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040361d lea lea ecx, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_ecx = (_ea);
    }
    /* 00403621 mov mov.d [esp + 0x44], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x44u;
    MX32(_ea) = (r_ebx);
    }
    /* 00403625 call call -0x1b1a */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40362au;
    { enum { x_sm_ = 0x42, x_fm_ = 0x40 }; XCALLRDK(0x401b10u, xd_00401b10, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 0040362a mov mov.d edx, [esp + 0x18] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    r_edx = (MX32(_ea));
    }
    /* 0040362e push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040362f lea lea eax, [esp + 0x50] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x50u;
    r_eax = (_ea);
    }
    /* 00403633 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403634 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403636u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403636u; }
    /* 00403636 add add esp, 0xc */
    r_esp += 0xcu;
    /* 00403639 cmp cmp.d [esp + 0x48], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    { u32 _a = (MX32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040363d je je +0x67 */
    if (((u32)cc_a == (u32)cc_b)) goto L_004036a6;
    /* 0040363f mov mov.d ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (MX32(_ea));
    }
    /* 00403643 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403644 lea lea edx, [esp + 0x48] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x48u;
    r_edx = (_ea);
    }
    /* 00403648 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403649 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40364bu;
    { enum { x_sm_ = 0x6, x_fm_ = 0x10 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40364bu; }
    /* 0040364b mov mov.d ecx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_ecx = (MX32(_ea));
    }
    /* 0040364f add add esp, 8 */
    r_esp += 0x8u;
    /* 00403652 xor xor ebp, ebp */
    { u32 _a = (r_ebp), _b = (r_ebp), _r = (_a ^ _b);
      r_ebp = (_r);
    }
    /* 00403654 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40365au;
    { enum { x_sm_ = 0x12, x_fm_ = 0x59 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40365au; }
    }
    /* 0040365a test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040365c jbe jbe +0x35 */
    if (((u32)cc_r == 0)) goto L_00403693;
    /* 0040365e mov mov edi, edi */
    r_edi = (r_edi);
L_00403660:
    /* 00403660 mov mov.d ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 00403664 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00403665 call call.d [0x405310] */
    { u32 _ea = (0x405310u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40366bu;
    { enum { x_sm_ = 0x42, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40366bu; }
    }
    /* 0040366b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040366c lea lea eax, [esp + 0x34c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34cu;
    r_eax = (_ea);
    }
    /* 00403673 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403674 call call.d [0x405278] */
    { u32 _ea = (0x405278u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40367au;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40367au; }
    }
    /* 0040367a mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040367c call call.d [0x405308] */
    { u32 _ea = (0x405308u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403682u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403682u; }
    }
    /* 00403682 mov mov.d ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (MX32(_ea));
    }
    /* 00403686 add add ebp, 1 */
    { u32 _a = (r_ebp), _b = (0x1u), _r = (_a + _b);
      r_ebp = (_r);
    }
    /* 00403689 call call.d [0x40530c] */
    { u32 _ea = (0x40530cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40368fu;
    { enum { x_sm_ = 0x12, x_fm_ = 0x59 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40368fu; }
    }
    /* 0040368f cmp cmp ebp, eax */
    { u32 _a = (r_ebp), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403691 jb jb -0x33 */
    if (((u32)cc_a < (u32)cc_b)) goto L_00403660;
L_00403693:
    /* 00403693 lea lea ecx, [esp + 0x30] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x30u;
    r_ecx = (_ea);
    }
    /* 00403697 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403698 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403699 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40369bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40369bu; }
    /* 0040369b lea lea edx, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_edx = (_ea);
    }
    /* 0040369f push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004036a0 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004036a1 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036a3u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036a3u; }
    /* 004036a3 add add esp, 0x10 */
    r_esp += 0x10u;
L_004036a6:
    /* 004036a6 mov mov.d eax, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_eax = (MX32(_ea));
    }
    /* 004036aa push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004036ab lea lea ecx, [esp + 0x54] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x54u;
    r_ecx = (_ea);
    }
    /* 004036af push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004036b0 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036b2u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x48 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036b2u; }
    /* 004036b2 lea lea edx, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_edx = (_ea);
    }
    /* 004036b6 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004036b7 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004036b8 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036bau;
    { enum { x_sm_ = 0x4, x_fm_ = 0x2c }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036bau; }
    /* 004036ba push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004036bb lea lea ecx, [esp + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4cu;
    r_ecx = (_ea);
    }
    /* 004036bf call call -0x1bb4 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036c4u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALLRDK(0x401b10u, xd_00401b10, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 004036c4 mov mov.d eax, [0x405038] */
    { u32 _ea = (0x405038u);
    r_eax = (M32(_ea));
    }
    /* 004036c9 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 004036cc mov mov.d [eax], esi */
    { u32 _ea = (r_eax);
    M32(_ea) = (r_esi);
    }
    /* 004036ce call call.d [0x4052c0] */
    { u32 _ea = (0x4052c0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036d4u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036d4u; }
    }
    /* 004036d4 mov mov.d ebp, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_ebp = (u32)(MX32(_ea));
    }
    /* 004036d8 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 004036da call call.d [0x405394] */
    { u32 _ea = (0x405394u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036e0u;
    { enum { x_sm_ = 0x12, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036e0u; }
    }
    /* 004036e0 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 004036e2 call call.d [0x405398] */
    { u32 _ea = (0x405398u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036e8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036e8u; }
    }
    /* 004036e8 mov mov ecx, ebp */
    r_ecx = (r_ebp);
    /* 004036ea call call.d [0x40539c] */
    { u32 _ea = (0x40539cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036f0u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036f0u; }
    }
    /* 004036f0 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004036f1 call call.d [0x405048] */
    { u32 _ea = (0x405048u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4036f7u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x48 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4036f7u; }
    }
    /* 004036f7 add add esp, 4 */
    r_esp += 0x4u;
    /* 004036fa cmp cmp.d [esp + 0x1c], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    { u32 _a = (MX32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004036fe je je +0x61 */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403761;
    /* 00403700 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403701 lea lea ecx, [esp + 0x7c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7cu;
    r_ecx = (_ea);
    }
    /* 00403705 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40370bu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40370bu; }
    }
    /* 0040370b push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040370c lea lea ecx, [esp + 0x7c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7cu;
    r_ecx = (_ea);
    }
    /* 00403710 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403711 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403712 lea lea edx, [esp + 0x35c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x35cu;
    r_edx = (_ea);
    }
    /* 00403719 push push 0x7f */
    r_esp -= 4; MX32(r_esp) = (0x7fu);
    /* 0040371b push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040371c call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403722u;
    { enum { x_sm_ = 0x6, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403722u; }
    }
    /* 00403722 mov mov.d ebp, [0x405160] */
    { u32 _ea = (0x405160u);
    r_ebp = (u32)(M32(_ea));
    }
    /* 00403728 mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 0040372a call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40372cu;
    { enum { x_sm_ = 0x12, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40372cu; }
    /* 0040372c lea lea ecx, [esp + 0x78] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x78u;
    r_ecx = (_ea);
    }
    /* 00403730 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403736u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x58 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403736u; }
    }
    /* 00403736 jmp jmp +0x2f */
    goto L_00403767;
L_00403738:
    /* 00403738 mov mov.d edx, [esp + 0x58] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    r_edx = (MX32(_ea));
    }
    /* 0040373c push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 0040373d lea lea eax, [esp + 0x344] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x344u;
    r_eax = (_ea);
    }
    /* 00403744 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403745 call call.d [0x405260] */
    { u32 _ea = (0x405260u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40374bu;
    { enum { x_sm_ = 0x5, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40374bu; }
    }
    /* 0040374b mov mov.d edi, [0x40523c] */
    { u32 _ea = (0x40523cu);
    r_edi = (M32(_ea));
    }
    /* 00403751 lea lea ecx, [esp + 0x60] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x60u;
    r_ecx = (_ea);
    }
    /* 00403755 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403756 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403757 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403759u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x4c }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403759u; }
    /* 00403759 add add esp, 0x10 */
    r_esp += 0x10u;
    /* 0040375c jmp jmp -0x145 */
    goto L_0040361c;
L_00403761:
    /* 00403761 mov mov.d ebp, [0x405160] */
    { u32 _ea = (0x405160u);
    r_ebp = (u32)(M32(_ea));
    }
L_00403767:
    /* 00403767 cmp cmp.d [esp + 0x20], ebx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    { u32 _a = (MX32(_ea)), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040376b je je +0x60 */
    if (((u32)cc_a == (u32)cc_b)) goto L_004037cd;
    /* 0040376d push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040376e lea lea ecx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_ecx = (_ea);
    }
    /* 00403772 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403778u;
    { enum { x_sm_ = 0x12, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403778u; }
    }
    /* 00403778 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00403779 lea lea eax, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_eax = (_ea);
    }
    /* 0040377d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040377e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040377f lea lea ecx, [esp + 0x364] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x364u;
    r_ecx = (_ea);
    }
    /* 00403786 push push 0x7e */
    r_esp -= 4; MX32(r_esp) = (0x7eu);
    /* 00403788 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403789 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40378fu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40378fu; }
    }
    /* 0040378f mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 00403791 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403793u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403793u; }
    /* 00403793 lea lea ecx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_ecx = (_ea);
    }
    /* 00403797 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40379du;
    { enum { x_sm_ = 0x2, x_fm_ = 0x8 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40379du; }
    }
    /* 0040379d push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040379e lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 004037a2 call call.d [0x405338] */
    { u32 _ea = (0x405338u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037a8u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037a8u; }
    }
    /* 004037a8 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004037a9 lea lea edx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edx = (_ea);
    }
    /* 004037ad push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004037ae push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004037af lea lea eax, [esp + 0x36c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x36cu;
    r_eax = (_ea);
    }
    /* 004037b6 push push 0x7d */
    r_esp -= 4; MX32(r_esp) = (0x7du);
    /* 004037b8 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004037b9 call call.d [0x405218] */
    { u32 _ea = (0x405218u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037bfu;
    { enum { x_sm_ = 0x5, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037bfu; }
    }
    /* 004037bf mov mov ecx, eax */
    r_ecx = (r_eax);
    /* 004037c1 call call ebp */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037c3u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(r_ebp); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037c3u; }
    /* 004037c3 lea lea ecx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ecx = (_ea);
    }
    /* 004037c7 call call.d [0x405340] */
    { u32 _ea = (0x405340u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037cdu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x58 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037cdu; }
    }
L_004037cd:
    /* 004037cd lea lea ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (_ea);
    }
    /* 004037d1 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004037d2 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004037d3 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037d5u;
    { enum { x_sm_ = 0x12, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037d5u; }
    /* 004037d5 mov mov.d edx, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_edx = (MX32(_ea));
    }
    /* 004037d9 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004037da lea lea eax, [esp + 0x28] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x28u;
    r_eax = (_ea);
    }
    /* 004037de push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004037df call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037e1u;
    { enum { x_sm_ = 0x5, x_fm_ = 0x0 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037e1u; }
    /* 004037e1 mov mov.d esi, [0x4050c8] */
    { u32 _ea = (0x4050c8u);
    r_esi = (M32(_ea));
    }
    /* 004037e7 push push 0x405928 */
    r_esp -= 4; MX32(r_esp) = (0x405928u);
    /* 004037ec push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004037f1 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4037f3u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x0 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4037f3u; }
    /* 004037f3 mov mov.d ecx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_ecx = (MX32(_ea));
    }
    /* 004037f7 mov mov.d edi, [0x405238] */
    { u32 _ea = (0x405238u);
    r_edi = (M32(_ea));
    }
    /* 004037fd push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004037fe call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403800u;
    { enum { x_sm_ = 0x42, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403800u; }
    /* 00403800 mov mov.d edx, [esp + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4cu;
    r_edx = (MX32(_ea));
    }
    /* 00403804 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403805 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403807u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403807u; }
    /* 00403807 mov mov.d eax, [esp + 0x4c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4cu;
    r_eax = (MX32(_ea));
    }
    /* 0040380b push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040380c call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40380eu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40380eu; }
    /* 0040380e push push 0x405918 */
    r_esp -= 4; MX32(r_esp) = (0x405918u);
    /* 00403813 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403818 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40381au;
    { enum { x_sm_ = 0x0, x_fm_ = 0x48 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40381au; }
    /* 0040381a push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040381b call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40381du;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40381du; }
    /* 0040381d mov mov.d ecx, [esp + 0x50] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x50u;
    r_ecx = (MX32(_ea));
    }
    /* 00403821 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403822 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403824u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403824u; }
    /* 00403824 push push 0x4058f4 */
    r_esp -= 4; MX32(r_esp) = (0x4058f4u);
    /* 00403829 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 0040382e call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403830u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403830u; }
    /* 00403830 mov mov.d edx, [esp + 0x58] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x58u;
    r_edx = (MX32(_ea));
    }
    /* 00403834 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403835 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403837u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403837u; }
    /* 00403837 add add esp, 0x40 */
    r_esp += 0x40u;
    /* 0040383a push push 0x4058dc */
    r_esp -= 4; MX32(r_esp) = (0x4058dcu);
    /* 0040383f push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403844 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403846u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403846u; }
    /* 00403846 mov mov.d eax, [esp + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 0040384a push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 0040384b call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40384du;
    { enum { x_sm_ = 0x1, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40384du; }
    /* 0040384d push push 0x4058d0 */
    r_esp -= 4; MX32(r_esp) = (0x4058d0u);
    /* 00403852 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403857 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403859u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403859u; }
    /* 00403859 mov mov.d ecx, [esp + 0xcc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xccu;
    r_ecx = (MX32(_ea));
    }
    /* 00403860 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403861 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403863u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403863u; }
    /* 00403863 push push 0x40588c */
    r_esp -= 4; MX32(r_esp) = (0x40588cu);
    /* 00403868 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 0040386d call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40386fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40386fu; }
    /* 0040386f mov mov.d edx, [esp + 0xb4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xb4u;
    r_edx = (MX32(_ea));
    }
    /* 00403876 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403877 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403879u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403879u; }
    /* 00403879 push push 0x405810 */
    r_esp -= 4; MX32(r_esp) = (0x405810u);
    /* 0040387e push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403883 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403885u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x28 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403885u; }
    /* 00403885 mov mov.d eax, [esp + 0x6c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x6cu;
    r_eax = (MX32(_ea));
    }
    /* 00403889 add add esp, 0x2c */
    r_esp += 0x2cu;
    /* 0040388c cmp cmp eax, ebx */
    { u32 _a = (r_eax), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040388e jne jne +0x5 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403895;
    /* 00403890 mov mov eax, 0x405a40 */
    r_eax = (0x405a40u);
L_00403895:
    /* 00403895 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403896 push push 0x405a1c */
    r_esp -= 4; MX32(r_esp) = (0x405a1cu);
    /* 0040389b call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40389du;
    { enum { x_sm_ = 0x1, x_fm_ = 0x20 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40389du; }
    /* 0040389d mov mov.d eax, [esp + 0x74] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x74u;
    r_eax = (MX32(_ea));
    }
    /* 004038a1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004038a2 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004038a7 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038a9u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038a9u; }
    /* 004038a9 mov mov.d ecx, [esp + 0x68] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x68u;
    r_ecx = (MX32(_ea));
    }
    /* 004038ad push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004038ae call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038b0u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038b0u; }
    /* 004038b0 mov mov.d edx, [esp + 0x68] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x68u;
    r_edx = (MX32(_ea));
    }
    /* 004038b4 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004038b5 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004038ba call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038bcu;
    { enum { x_sm_ = 0x4, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038bcu; }
    /* 004038bc mov mov.d eax, [esp + 0x6c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x6cu;
    r_eax = (MX32(_ea));
    }
    /* 004038c0 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004038c1 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038c3u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038c3u; }
    /* 004038c3 mov mov.d ecx, [esp + 0x6c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x6cu;
    r_ecx = (MX32(_ea));
    }
    /* 004038c7 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004038c8 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004038cd call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038cfu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x40 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038cfu; }
    /* 004038cf mov mov.d edx, [esp + 0x70] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x70u;
    r_edx = (MX32(_ea));
    }
    /* 004038d3 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 004038d4 call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038d6u;
    { enum { x_sm_ = 0x4, x_fm_ = 0x40 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038d6u; }
    /* 004038d6 mov mov.d eax, [esp + 0x70] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x70u;
    r_eax = (MX32(_ea));
    }
    /* 004038da push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004038db call call edi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038ddu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x20 }; XCALL(r_edi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038ddu; }
    /* 004038dd mov mov.d ecx, [esp + 0x68] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x68u;
    r_ecx = (MX32(_ea));
    }
    /* 004038e1 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004038e2 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004038e7 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038e9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x20 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038e9u; }
    /* 004038e9 push push 0x405808 */
    r_esp -= 4; MX32(r_esp) = (0x405808u);
    /* 004038ee push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 004038f3 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038f5u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038f5u; }
    /* 004038f5 add add esp, 0x40 */
    r_esp += 0x40u;
    /* 004038f8 call call.d [0x405204] */
    { u32 _ea = (0x405204u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4038feu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x20 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4038feu; }
    }
    /* 004038fe push push 0x4057fc */
    r_esp -= 4; MX32(r_esp) = (0x4057fcu);
    /* 00403903 push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403908 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40390au;
    { enum { x_sm_ = 0x0, x_fm_ = 0x20 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40390au; }
    /* 0040390a push push 0x4057c4 */
    r_esp -= 4; MX32(r_esp) = (0x4057c4u);
    /* 0040390f push push 0x4059c4 */
    r_esp -= 4; MX32(r_esp) = (0x4059c4u);
    /* 00403914 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403916u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x5 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403916u; }
    /* 00403916 mov mov.d ecx, [esp + 0x7cc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x7ccu;
    r_ecx = (MX32(_ea));
    }
    /* 0040391d add add esp, 0x10 */
    r_esp += 0x10u;
    /* 00403920 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00403921 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00403922 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 00403923 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00403924 xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00403926 call call +0x45d */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x40392bu;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x40392bu; }
    /* 0040392b add add esp, 0x7b0 */
    r_esp += 0x7b0u;
    /* 00403931 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403990 ---- */
void XRC_CC xf_00402230(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00403990(XCtx *c);
XRC_THUNK(00403990)
void XRC_CC xf_00403990(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403990u)
    /* 00403990 sub sub esp, 0x10c */
    r_esp -= 0x10cu;
    /* 00403996 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 0040399b xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040399d mov mov.d [esp + 0x108], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x108u;
    MX32(_ea) = (r_eax);
    }
    /* 004039a4 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004039a5 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004039a6 mov mov.d esi, [esp + 0x120] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x120u;
    r_esi = (MX32(_ea));
    }
    /* 004039ad mov mov.b al, [esi] */
    { u32 _ea = (r_esi);
    SET8L(r_eax, M8(_ea));
    }
    /* 004039af test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004039b1 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004039b2 mov mov ebx, 1 */
    r_ebx = (0x1u);
    /* 004039b7 mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 004039b9 je je +0x33 */
    if (((u8)cc_r == 0)) goto L_004039ee;
    /* 004039bb jmp jmp +0x3 */
    goto L_004039c0;
L_004039c0:
    /* 004039c0 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004039c2 je je +0x2a */
    if (((u8)cc_r == 0)) goto L_004039ee;
L_004039c4:
    /* 004039c4 cmp cmp al, 0x20 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004039c6 jne jne +0xc */
    if (((u8)cc_a != (u8)cc_b)) goto L_004039d4;
    /* 004039c8 mov mov.b al, [ecx + 0x1] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x1u;
    SET8L(r_eax, MX8(_ea));
    }
    /* 004039cb add add ecx, 1 */
    { u32 _a = (r_ecx), _b = (0x1u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004039ce test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004039d0 jne jne -0xe */
    if (((u8)cc_r != 0)) goto L_004039c4;
    /* 004039d2 jmp jmp +0x1a */
    goto L_004039ee;
L_004039d4:
    /* 004039d4 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004039d6 je je +0x16 */
    if (((u8)cc_r == 0)) goto L_004039ee;
    /* 004039d8 add add ebx, 1 */
    { u32 _a = (r_ebx), _b = (0x1u), _r = (_a + _b);
      r_ebx = (_r);
    }
    /* 004039db jmp jmp +0x3 */
    goto L_004039e0;
L_004039e0:
    /* 004039e0 cmp cmp al, 0x20 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004039e2 je je -0x24 */
    if (((u8)cc_a == (u8)cc_b)) goto L_004039c0;
    /* 004039e4 mov mov.b al, [ecx + 0x1] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x1u;
    SET8L(r_eax, MX8(_ea));
    }
    /* 004039e7 add add ecx, 1 */
    { u32 _a = (r_ecx), _b = (0x1u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004039ea test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004039ec jne jne -0xe */
    if (((u8)cc_r != 0)) goto L_004039e0;
L_004039ee:
    /* 004039ee lea lea eax, [ebx*4] */
    { u32 _ea = (r_ebx * 4);
    r_eax = (_ea);
    }
    /* 004039f5 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004039f6 call call.d [0x4050b4] */
    { u32 _ea = (0x4050b4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4039fcu;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4039fcu; }
    }
    /* 004039fc add add esp, 4 */
    r_esp += 0x4u;
    /* 004039ff cmp cmp.b [esi], 0 */
    { u32 _ea = (r_esi);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a02 mov mov edi, eax */
    r_edi = (r_eax);
    /* 00403a04 mov mov eax, esi */
    r_eax = (r_esi);
    /* 00403a06 je je +0x45 */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a4d;
    /* 00403a08 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a0b lea lea ecx, [edi + 0x4] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x4u;
    r_ecx = (_ea);
    }
    /* 00403a0e je je +0x3d */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a4d;
L_00403a10:
    /* 00403a10 cmp cmp.b [eax], 0x20 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a13 jne jne +0x8 */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403a1d;
    /* 00403a15 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00403a18 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a1b jne jne -0xd */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403a10;
L_00403a1d:
    /* 00403a1d cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a20 je je +0x2b */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a4d;
    /* 00403a22 mov mov.d [ecx], eax */
    { u32 _ea = (r_ecx);
    M32(_ea) = (r_eax);
    }
    /* 00403a24 add add ecx, 4 */
    { u32 _a = (r_ecx), _b = (0x4u), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 00403a27 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a2a je je +0x21 */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a4d;
    /* 00403a2c lea lea esp, [esp] */
    { u32 _ea = (r_esp);
    r_esp = (_ea);
    }
L_00403a30:
    /* 00403a30 cmp cmp.b [eax], 0x20 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a33 je je +0x8 */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a3d;
    /* 00403a35 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00403a38 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a3b jne jne -0xd */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403a30;
L_00403a3d:
    /* 00403a3d cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a40 je je +0xb */
    if (((u8)cc_a == (u8)cc_b)) goto L_00403a4d;
    /* 00403a42 mov mov.b [eax], 0 */
    { u32 _ea = (r_eax);
    M8(_ea) = (0x0u);
    }
    /* 00403a45 add add eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00403a48 cmp cmp.b [eax], 0 */
    { u32 _ea = (r_eax);
    { u32 _a = (M8(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403a4b jne jne -0x3d */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403a10;
L_00403a4d:
    /* 00403a4d push push 0x104 */
    r_esp -= 4; MX32(r_esp) = (0x104u);
    /* 00403a52 lea lea ecx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_ecx = (_ea);
    }
    /* 00403a56 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403a57 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403a59 call call.d [0x40507c] */
    { u32 _ea = (0x40507cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a5fu;
    { enum { x_sm_ = 0x43, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a5fu; }
    }
    /* 00403a5f lea lea edx, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_edx = (_ea);
    }
    /* 00403a63 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403a65 mov mov.d [edi], edx */
    { u32 _ea = (r_edi);
    M32(_ea) = (r_edx);
    }
    /* 00403a67 call call.d [0x40500c] */
    { u32 _ea = (0x40500cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a6du;
    { enum { x_sm_ = 0x4, x_fm_ = 0x69 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a6du; }
    }
    /* 00403a6d add add esp, 4 */
    r_esp += 0x4u;
    /* 00403a70 cmp cmp eax, 0xc */
    { u32 _a = (r_eax), _b = (0xcu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403a73 je je +0xe */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403a83;
    /* 00403a75 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403a76 call call.d [0x405000] */
    { u32 _ea = (0x405000u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a7cu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x68 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a7cu; }
    }
    /* 00403a7c add add esp, 4 */
    r_esp += 0x4u;
    /* 00403a7f xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 00403a81 jmp jmp +0x21 */
    goto L_00403aa4;
L_00403a83:
    /* 00403a83 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403a84 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403a85 call call -0x185a */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a8au;
    { enum { x_sm_ = 0x20, x_fm_ = 0x0 }; XCALLDK(0x402230u, xf_00402230, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a8au; }
    /* 00403a8a push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403a8c call call.d [0x405004] */
    { u32 _ea = (0x405004u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a92u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a92u; }
    }
    /* 00403a92 push push 0x4059a4 */
    r_esp -= 4; MX32(r_esp) = (0x4059a4u);
    /* 00403a97 call call.d [0x4050c8] */
    { u32 _ea = (0x4050c8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403a9du;
    { enum { x_sm_ = 0x0, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403a9du; }
    }
    /* 00403a9d mov mov.d esi, [esp + 0x1c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    r_esi = (MX32(_ea));
    }
    /* 00403aa1 add add esp, 0x10 */
    r_esp += 0x10u;
L_00403aa4:
    /* 00403aa4 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403aa5 call call.d [0x4050b8] */
    { u32 _ea = (0x4050b8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403aabu;
    { enum { x_sm_ = 0x20, x_fm_ = 0x34 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403aabu; }
    }
    /* 00403aab mov mov.d ecx, [esp + 0x118] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x118u;
    r_ecx = (MX32(_ea));
    }
    /* 00403ab2 add add esp, 4 */
    r_esp += 0x4u;
    /* 00403ab5 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00403ab6 mov mov eax, esi */
    r_eax = (r_esi);
    /* 00403ab8 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00403ab9 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00403aba xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00403abc call call +0x2c7 */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ac1u;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x403ac1u; }
    /* 00403ac1 add add esp, 0x10c */
    r_esp += 0x10cu;
    /* 00403ac7 ret ret 0x10 */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(16); }
}

/* ---- 00403ad0 ---- */
void XRC_CC xf_00403ad0(XCtx *c);
u32 XRC_CC xd_00403ad0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00403ad0)
void XRC_CC xf_00403ad0(XCtx *c) XRC_DWRAP(00403ad0, 0x0u)
u32 XRC_CC xd_00403ad0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x403ad0u)
    /* 00403ad0 mov mov.d eax, [0x40a038] */
    { u32 _ea = (0x40a038u);
    r_eax = (M32(_ea));
    }
    /* 00403ad5 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00403ae0 ---- */
void XRC_CC xf_00403ae0(XCtx *c);
u32 XRC_CC xd_00403ae0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00403ae0)
void XRC_CC xf_00403ae0(XCtx *c) XRC_DWRAP(00403ae0, 0x0u)
u32 XRC_CC xd_00403ae0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x403ae0u)
    /* 00403ae0 mov mov.d eax, [0x40a034] */
    { u32 _ea = (0x40a034u);
    r_eax = (M32(_ea));
    }
    /* 00403ae5 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00403af0 ---- */
void XRC_CC xf_00403af0(XCtx *c);
XRC_THUNK(00403af0)
void XRC_CC xf_00403af0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403af0u)
    /* 00403af0 sub sub esp, 0x1c */
    r_esp -= 0x1cu;
    /* 00403af3 mov mov.d eax, [0x4051e8] */
    { u32 _ea = (0x4051e8u);
    r_eax = (M32(_ea));
    }
    /* 00403af8 mov mov.d ecx, [0x4051e4] */
    { u32 _ea = (0x4051e4u);
    r_ecx = (M32(_ea));
    }
    /* 00403afe push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403aff push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00403b00 mov mov.d esi, [0x40a034] */
    { u32 _ea = (0x40a034u);
    r_esi = (M32(_ea));
    }
    /* 00403b06 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403b07 mov mov.d [esp + 0x14], ecx */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    MX32(_ea) = (r_ecx);
    }
    /* 00403b0b mov mov.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    MX32(_ea) = (r_eax);
    }
    /* 00403b0f mov mov.d [esp + 0x20], 0x405a6c */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    MX32(_ea) = (0x405a6cu);
    }
    /* 00403b17 mov mov.d [esp + 0x24], 0x405a78 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    MX32(_ea) = (0x405a78u);
    }
    /* 00403b1f mov mov.d [esp + 0x18], 0x40a03c */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x18u;
    MX32(_ea) = (0x40a03cu);
    }
    /* 00403b27 mov mov.d [esp + 0x1c], 0x40a030 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x1cu;
    MX32(_ea) = (0x40a030u);
    }
    /* 00403b2f mov mov.w [esp + 0xc], 8 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xcu;
    MX16(_ea) = (0x8u);
    }
    /* 00403b36 mov mov.w [esp + 0xe], 0xc */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xeu;
    MX16(_ea) = (0xcu);
    }
    /* 00403b3d mov mov.d edi, [esi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esi) + 0x10u;
    r_edi = (MX32(_ea));
    }
    /* 00403b40 mov mov.d ebx, [edi + 0x10] */
    { XEA_T _ea = (XEA_T)(r_edi) + 0x10u;
    r_ebx = (MX32(_ea));
    }
    /* 00403b43 push push 2 */
    r_esp -= 4; MX32(r_esp) = (0x2u);
    /* 00403b45 lea lea edx, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edx = (_ea);
    }
    /* 00403b49 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403b4a mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00403b4c call call.d [0x405344] */
    { u32 _ea = (0x405344u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403b52u;
    { enum { x_sm_ = 0x6f, x_fm_ = 0x40 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403b52u; }
    }
    /* 00403b52 mov mov ecx, edi */
    r_ecx = (r_edi);
    /* 00403b54 call call.d [0x4051dc] */
    { u32 _ea = (0x4051dcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403b5au;
    { enum { x_sm_ = 0x2, x_fm_ = 0x9 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403b5au; }
    }
    /* 00403b5a mov mov.d ecx, [eax + ebx*4] */
    { u32 _ea = (r_eax + r_ebx * 4);
    r_ecx = (M32(_ea));
    }
    /* 00403b5d lea lea eax, [eax + ebx*4] */
    { u32 _ea = (r_eax + r_ebx * 4);
    r_eax = (_ea);
    }
    /* 00403b60 push push 4 */
    r_esp -= 4; MX32(r_esp) = (0x4u);
    /* 00403b62 mov mov.w [ecx + 0x20], 4 */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x20u;
    MX16(_ea) = (0x4u);
    }
    /* 00403b68 call call.d [0x4051d8] */
    { u32 _ea = (0x4051d8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403b6eu;
    { enum { x_sm_ = 0x3, x_fm_ = 0x28 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403b6eu; }
    }
    /* 00403b6e push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403b6f lea lea eax, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_eax = (_ea);
    }
    /* 00403b73 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403b74 lea lea ecx, [esp + 0x20] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x20u;
    r_ecx = (_ea);
    }
    /* 00403b78 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403b79 lea lea edx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_edx = (_ea);
    }
    /* 00403b7d push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403b7e mov mov ecx, esi */
    r_ecx = (r_esi);
    /* 00403b80 call call.d [0x4051d4] */
    { u32 _ea = (0x4051d4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403b86u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403b86u; }
    }
    /* 00403b86 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00403b87 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00403b88 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00403b89 add add esp, 0x1c */
    r_esp += 0x1cu;
    /* 00403b8c ret ret */
    { enum { x_sm_ = 0x68, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403b90 ---- */
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00403b90(XCtx *c);
XRC_THUNK(00403b90)
void XRC_CC xf_00403b90(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403b90u)
    /* 00403b90 sub sub esp, 0xc */
    r_esp -= 0xcu;
    /* 00403b93 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 00403b98 xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00403b9a mov mov.d [esp + 0x8], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    MX32(_ea) = (r_eax);
    }
    /* 00403b9e mov mov.d ecx, [0x4051f4] */
    { u32 _ea = (0x4051f4u);
    r_ecx = (M32(_ea));
    }
    /* 00403ba4 mov mov.d edx, [0x4051f0] */
    { u32 _ea = (0x4051f0u);
    r_edx = (M32(_ea));
    }
    /* 00403baa push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403bac push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403bae push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403bb0 lea lea eax, [esp + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xcu;
    r_eax = (_ea);
    }
    /* 00403bb4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403bb5 push push 8 */
    r_esp -= 4; MX32(r_esp) = (0x8u);
    /* 00403bb7 push push 0x405a4c */
    r_esp -= 4; MX32(r_esp) = (0x405a4cu);
    /* 00403bbc push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403bbd push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403bbe push push 0x40a038 */
    r_esp -= 4; MX32(r_esp) = (0x40a038u);
    /* 00403bc3 mov mov.d [esp + 0x24], 0x405a80 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    MX32(_ea) = (0x405a80u);
    }
    /* 00403bcb call call.d [0x405280] */
    { u32 _ea = (0x405280u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403bd1u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x7d }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403bd1u; }
    }
    /* 00403bd1 mov mov.d ecx, [esp + 0x2c] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x2cu;
    r_ecx = (MX32(_ea));
    }
    /* 00403bd5 add add esp, 0x24 */
    r_esp += 0x24u;
    /* 00403bd8 xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00403bda call call +0x1a9 */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x403bdfu;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x403bdfu; }
    /* 00403bdf add add esp, 0xc */
    r_esp += 0xcu;
    /* 00403be2 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403bf0 ---- */
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00403d88(XCtx *c);
void XRC_CC xf_00403bf0(XCtx *c);
XRC_THUNK(00403bf0)
void XRC_CC xf_00403bf0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403bf0u)
    /* 00403bf0 sub sub esp, 0x14 */
    r_esp -= 0x14u;
    /* 00403bf3 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 00403bf8 xor xor eax, esp */
    { u32 _a = (r_eax), _b = (r_esp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00403bfa mov mov.d [esp + 0x10], eax */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    MX32(_ea) = (r_eax);
    }
    /* 00403bfe mov mov.d ecx, [0x405364] */
    { u32 _ea = (0x405364u);
    r_ecx = (M32(_ea));
    }
    /* 00403c04 mov mov.d edx, [0x405360] */
    { u32 _ea = (0x405360u);
    r_edx = (M32(_ea));
    }
    /* 00403c0a push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403c0c push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403c0e push push 0x403af0 */
    r_esp -= 4; MX32(r_esp) = (0x403af0u);
    /* 00403c13 lea lea eax, [esp + 0xc] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0xcu;
    r_eax = (_ea);
    }
    /* 00403c17 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403c18 push push 0x10 */
    r_esp -= 4; MX32(r_esp) = (0x10u);
    /* 00403c1a push push 0x405a60 */
    r_esp -= 4; MX32(r_esp) = (0x405a60u);
    /* 00403c1f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403c20 push push edx */
    r_esp -= 4; MX32(r_esp) = (r_edx);
    /* 00403c21 push push 0x40a034 */
    r_esp -= 4; MX32(r_esp) = (0x40a034u);
    /* 00403c26 mov mov.d [esp + 0x24], 0x405ad0 */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x24u;
    MX32(_ea) = (0x405ad0u);
    }
    /* 00403c2e call call.d [0x405280] */
    { u32 _ea = (0x405280u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403c34u;
    { enum { x_sm_ = 0x7, x_fm_ = 0x7d }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403c34u; }
    }
    /* 00403c34 mov mov.d ecx, [esp + 0x34] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x34u;
    r_ecx = (MX32(_ea));
    }
    /* 00403c38 add add esp, 0x24 */
    r_esp += 0x24u;
    /* 00403c3b xor xor ecx, esp */
    { u32 _a = (r_ecx), _b = (r_esp), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00403c3d call call +0x146 */
    { u32 _a = r_ecx, _b = M32(0x40a008u), _r = _a - _b; (void)_r;
    if (_a != _b) {{ XEA_T x_s_ = r_esp;
    x_ra_ = 0x403c42u;
    XCALLRDK(0x403d88u, xd_00403d88, 256);
    r_esp = x_s_ + 0x0u; }} else MX32(r_esp - 4) = 0x403c42u; }
    /* 00403c42 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 00403c45 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403d16 ---- */
void XRC_CC xf_00403d16(XCtx *c);
XRC_THUNK(00403d16)
void XRC_CC xf_00403d16(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d16u)
    /* 00403d16 jmp jmp.d [0x40518c] */
    { u32 _ea = (0x40518cu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d1c ---- */
void XRC_CC xf_00403d1c(XCtx *c);
XRC_THUNK(00403d1c)
void XRC_CC xf_00403d1c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d1cu)
    /* 00403d1c jmp jmp.d [0x405190] */
    { u32 _ea = (0x405190u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d22 ---- */
void XRC_CC xf_00403d22(XCtx *c);
XRC_THUNK(00403d22)
void XRC_CC xf_00403d22(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d22u)
    /* 00403d22 jmp jmp.d [0x405194] */
    { u32 _ea = (0x405194u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d28 ---- */
void XRC_CC xf_00403d28(XCtx *c);
XRC_THUNK(00403d28)
void XRC_CC xf_00403d28(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d28u)
    /* 00403d28 jmp jmp.d [0x405198] */
    { u32 _ea = (0x405198u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d2e ---- */
void XRC_CC xf_00403d2e(XCtx *c);
XRC_THUNK(00403d2e)
void XRC_CC xf_00403d2e(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d2eu)
    /* 00403d2e jmp jmp.d [0x40519c] */
    { u32 _ea = (0x40519cu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d34 ---- */
void XRC_CC xf_00403d34(XCtx *c);
XRC_THUNK(00403d34)
void XRC_CC xf_00403d34(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d34u)
    /* 00403d34 jmp jmp.d [0x4051a0] */
    { u32 _ea = (0x4051a0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d3a ---- */
void XRC_CC xf_00403d3a(XCtx *c);
XRC_THUNK(00403d3a)
void XRC_CC xf_00403d3a(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d3au)
    /* 00403d3a jmp jmp.d [0x4051a4] */
    { u32 _ea = (0x4051a4u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d40 ---- */
void XRC_CC xf_00403d40(XCtx *c);
XRC_THUNK(00403d40)
void XRC_CC xf_00403d40(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d40u)
    /* 00403d40 jmp jmp.d [0x4051a8] */
    { u32 _ea = (0x4051a8u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d46 ---- */
void XRC_CC xf_00403d46(XCtx *c);
XRC_THUNK(00403d46)
void XRC_CC xf_00403d46(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d46u)
    /* 00403d46 jmp jmp.d [0x4051ac] */
    { u32 _ea = (0x4051acu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d4c ---- */
void XRC_CC xf_00403d4c(XCtx *c);
XRC_THUNK(00403d4c)
void XRC_CC xf_00403d4c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d4cu)
    /* 00403d4c jmp jmp.d [0x4051b0] */
    { u32 _ea = (0x4051b0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d52 ---- */
void XRC_CC xf_00403d52(XCtx *c);
XRC_THUNK(00403d52)
void XRC_CC xf_00403d52(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d52u)
    /* 00403d52 jmp jmp.d [0x4051b4] */
    { u32 _ea = (0x4051b4u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d58 ---- */
void XRC_CC xf_00403d58(XCtx *c);
XRC_THUNK(00403d58)
void XRC_CC xf_00403d58(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d58u)
    /* 00403d58 jmp jmp.d [0x4051b8] */
    { u32 _ea = (0x4051b8u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d5e ---- */
void XRC_CC xf_00403d5e(XCtx *c);
XRC_THUNK(00403d5e)
void XRC_CC xf_00403d5e(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d5eu)
    /* 00403d5e jmp jmp.d [0x4051bc] */
    { u32 _ea = (0x4051bcu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d64 ---- */
void XRC_CC xf_00403d64(XCtx *c);
XRC_THUNK(00403d64)
void XRC_CC xf_00403d64(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d64u)
    /* 00403d64 jmp jmp.d [0x4051c0] */
    { u32 _ea = (0x4051c0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d6a ---- */
void XRC_CC xf_00403d6a(XCtx *c);
XRC_THUNK(00403d6a)
void XRC_CC xf_00403d6a(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d6au)
    /* 00403d6a jmp jmp.d [0x4051c4] */
    { u32 _ea = (0x4051c4u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d70 ---- */
void XRC_CC xf_00403d70(XCtx *c);
XRC_THUNK(00403d70)
void XRC_CC xf_00403d70(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d70u)
    /* 00403d70 jmp jmp.d [0x4051c8] */
    { u32 _ea = (0x4051c8u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d76 ---- */
void XRC_CC xf_00403d76(XCtx *c);
XRC_THUNK(00403d76)
void XRC_CC xf_00403d76(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d76u)
    /* 00403d76 jmp jmp.d [0x4051cc] */
    { u32 _ea = (0x4051ccu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d7c ---- */
void XRC_CC xf_00403d7c(XCtx *c);
XRC_THUNK(00403d7c)
void XRC_CC xf_00403d7c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d7cu)
    /* 00403d7c jmp jmp.d [0x4051d0] */
    { u32 _ea = (0x4051d0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d82 ---- */
void XRC_CC xf_00403d82(XCtx *c);
XRC_THUNK(00403d82)
void XRC_CC xf_00403d82(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403d82u)
    /* 00403d82 jmp jmp.d [0x4050cc] */
    { u32 _ea = (0x4050ccu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00403d88 ---- */
u32 XRC_CC xd_004040e6(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_004040e6(XCtx *c);
void XRC_CC xf_00403d88(XCtx *c);
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00403d88)
void XRC_CC xf_00403d88(XCtx *c) XRC_DWRAP(00403d88, 0x0u)
u32 XRC_CC xd_00403d88(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x403d88u)
    /* 00403d88 cmp cmp.d ecx, [0x40a008] */
    { u32 _ea = (0x40a008u);
    { u32 _a = (r_ecx), _b = (M32(_ea)), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403d8e jne jne +0x2 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403d92;
    /* 00403d90 ret ret */
    { enum { x_sm_ = 0x6, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
L_00403d92:
    /* 00403d92 jmp jmp +0x34f */
    { u32 x_ip_ = MX32(r_esp); r_esp += 4; XEA_T x_s_ = r_esp;
    x_ra_ = x_ip_;
    XCALLRDK(0x4040e6u, xd_004040e6, 256);
    r_esp = x_s_ + 0x0u;
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN_D(0);
}

/* ---- 00403da0 ---- */
void XRC_CC xf_004041f0(XCtx *c);
void XRC_CC xf_00403da0(XCtx *c);
XRC_THUNK(00403da0)
void XRC_CC xf_00403da0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403da0u)
    /* 00403da0 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403da1 lea lea ecx, [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    r_ecx = (_ea);
    }
    /* 00403da5 sub sub ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      r_ecx = (_r);
    }
    /* 00403da7 and and ecx, 0xf */
    { u32 _a = (r_ecx), _b = (0xfu), _r = (_a & _b);
      r_ecx = (_r);
    }
    /* 00403daa add add eax, ecx */
    { u32 _a = (r_eax), _b = (r_ecx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_eax = (_r);
    }
    /* 00403dac sbb sbb ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a - _b - cf);
      r_ecx = (_r);
    }
    /* 00403dae or or eax, ecx */
    { u32 _a = (r_eax), _b = (r_ecx), _r = (_a | _b);
      r_eax = (_r);
    }
    /* 00403db0 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403db1 jmp jmp +0x43a */
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALLDK(0x4041f0u, xf_004041f0, 0);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
}

/* ---- 00403db6 ---- */
void XRC_CC xf_004041f0(XCtx *c);
void XRC_CC xf_00403db6(XCtx *c);
XRC_THUNK(00403db6)
void XRC_CC xf_00403db6(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403db6u)
    /* 00403db6 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403db7 lea lea ecx, [esp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x8u;
    r_ecx = (_ea);
    }
    /* 00403dbb sub sub ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      r_ecx = (_r);
    }
    /* 00403dbd and and ecx, 7 */
    { u32 _a = (r_ecx), _b = (0x7u), _r = (_a & _b);
      r_ecx = (_r);
    }
    /* 00403dc0 add add eax, ecx */
    { u32 _a = (r_eax), _b = (r_ecx), _r = (_a + _b);
      cf = xcf_add(4, _a, _r);
      r_eax = (_r);
    }
    /* 00403dc2 sbb sbb ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a - _b - cf);
      r_ecx = (_r);
    }
    /* 00403dc4 or or eax, ecx */
    { u32 _a = (r_eax), _b = (r_ecx), _r = (_a | _b);
      r_eax = (_r);
    }
    /* 00403dc6 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403dc7 jmp jmp +0x424 */
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALLDK(0x4041f0u, xf_004041f0, 0);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
}

/* ---- 00403dd0 ---- */
void XRC_CC xf_00404311(XCtx *c);
void XRC_CC xf_00404266(XCtx *c);
void XRC_CC xf_00403dd0(XCtx *c);
XRC_THUNK(00403dd0)
void XRC_CC xf_00403dd0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403dd0u)
    /* 00403dd0 push push 0x404347 */
    r_esp -= 4; MX32(r_esp) = (0x404347u);
    /* 00403dd5 call call +0x537 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ddau;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404311u, xf_00404311, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ddau; }
    /* 00403dda mov mov.d eax, [0x40a394] */
    { u32 _ea = (0x40a394u);
    r_eax = (M32(_ea));
    }
    /* 00403ddf mov mov.d [esp], 0x40a058 */
    { u32 _ea = (r_esp);
    M32(_ea) = (0x40a058u);
    }
    /* 00403de6 push push.d [0x40a390] */
    { u32 _ea = (0x40a390u);
    r_esp -= 4; MX32(r_esp) = (M32(_ea));
    }
    /* 00403dec mov mov.d [0x40a058], eax */
    { u32 _ea = (0x40a058u);
    M32(_ea) = (r_eax);
    }
    /* 00403df1 push push 0x40a048 */
    r_esp -= 4; MX32(r_esp) = (0x40a048u);
    /* 00403df6 push push 0x40a04c */
    r_esp -= 4; MX32(r_esp) = (0x40a04cu);
    /* 00403dfb push push 0x40a044 */
    r_esp -= 4; MX32(r_esp) = (0x40a044u);
    /* 00403e00 call call.d [0x4050ac] */
    { u32 _ea = (0x4050acu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e06u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x3 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e06u; }
    }
    /* 00403e06 add add esp, 0x14 */
    r_esp += 0x14u;
    /* 00403e09 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403e0b mov mov.d [0x40a054], eax */
    { u32 _ea = (0x40a054u);
    M32(_ea) = (r_eax);
    }
    /* 00403e10 jge jge +0x8 */
    if (((s32)cc_r >= 0)) goto L_00403e1a;
    /* 00403e12 push push 8 */
    r_esp -= 4; MX32(r_esp) = (0x8u);
    /* 00403e14 call call +0x44d */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e19u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404266u, xf_00404266, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e19u; }
    /* 00403e19 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
L_00403e1a:
    /* 00403e1a ret ret */
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403e1b ---- */
void XRC_CC xf_004044c8(XCtx *c);
void XRC_CC xf_00404266(XCtx *c);
void XRC_CC xf_004044c2(XCtx *c);
void XRC_CC xf_004044bc(XCtx *c);
u32 XRC_CC xd_00404400(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00404400(XCtx *c);
void XRC_CC xf_00403990(XCtx *c);
void XRC_CC xf_0040450d(XCtx *c);
void XRC_CC xf_00403e1b(XCtx *c);
XRC_THUNK(00403e1b)
void XRC_CC xf_00403e1b(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403e1bu)
    /* 00403e1b push push 0x58 */
    r_esp -= 4; MX32(r_esp) = (0x58u);
    /* 00403e1d push push 0x405bb8 */
    r_esp -= 4; MX32(r_esp) = (0x405bb8u);
    /* 00403e22 call call +0x6a1 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e27u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x18 }; XCALLDK(0x4044c8u, xf_004044c8, 8); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e27u; }
    /* 00403e27 xor xor ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a ^ _b);
      r_ebx = (_r);
    }
    /* 00403e29 mov mov.d [ebp - 0x1c], ebx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    MX32(_ea) = (r_ebx);
    }
    /* 00403e2c mov mov.d [ebp - 0x4], ebx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (r_ebx);
    }
    /* 00403e2f lea lea eax, [ebp - 0x68] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x68u;
    r_eax = (_ea);
    }
    /* 00403e32 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403e33 call call.d [0x405080] */
    { u32 _ea = (0x405080u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e39u;
    { enum { x_sm_ = 0x9, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e39u; }
    }
    /* 00403e39 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00403e40 mov mov.d [ebp - 0x4], 1 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0x1u);
    }
    /* 00403e47 mov mov.d eax, [0x18] */
    { u32 _ea = (XRC_SEG_FS + (0x18u));
    r_eax = (M32(_ea));
    }
    /* 00403e4d mov mov.d esi, [eax + 0x4] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x4u;
    r_esi = (MX32(_ea));
    }
    /* 00403e50 mov mov edi, 0x40a3a8 */
    r_edi = (0x40a3a8u);
L_00403e55:
    /* 00403e55 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403e57 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00403e58 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403e59 call call.d [0x405084] */
    { u32 _ea = (0x405084u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e5fu;
    { enum { x_sm_ = 0x61, x_fm_ = 0x7f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e5fu; }
    }
    /* 00403e5f test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403e61 je je +0x18 */
    if (((u32)cc_r == 0)) goto L_00403e7b;
    /* 00403e63 cmp cmp eax, esi */
    { u32 _a = (r_eax), _b = (r_esi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403e65 jne jne +0x7 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403e6e;
    /* 00403e67 xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 00403e69 inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
    /* 00403e6a mov mov ebx, esi */
    r_ebx = (r_esi);
    /* 00403e6c jmp jmp +0x10 */
    goto L_00403e7e;
L_00403e6e:
    /* 00403e6e push push 0x3e8 */
    r_esp -= 4; MX32(r_esp) = (0x3e8u);
    /* 00403e73 call call.d [0x40508c] */
    { u32 _ea = (0x40508cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e79u;
    { enum { x_sm_ = 0x28, x_fm_ = 0x7f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e79u; }
    }
    /* 00403e79 jmp jmp -0x26 */
    goto L_00403e55;
L_00403e7b:
    /* 00403e7b xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 00403e7d inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
L_00403e7e:
    /* 00403e7e mov mov.d eax, [0x40a3a4] */
    { u32 _ea = (0x40a3a4u);
    r_eax = (M32(_ea));
    }
    /* 00403e83 cmp cmp eax, esi */
    { u32 _a = (r_eax), _b = (r_esi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403e85 jne jne +0xa */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403e91;
    /* 00403e87 push push 0x1f */
    r_esp -= 4; MX32(r_esp) = (0x1fu);
    /* 00403e89 call call +0x3d8 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403e8eu;
    { enum { x_sm_ = 0x29, x_fm_ = 0x7c }; XCALLDK(0x404266u, xf_00404266, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403e8eu; }
    /* 00403e8e pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403e8f jmp jmp +0x2f */
    goto L_00403ec0;
L_00403e91:
    /* 00403e91 mov mov.d eax, [0x40a3a4] */
    { u32 _ea = (0x40a3a4u);
    r_eax = (M32(_ea));
    }
    /* 00403e96 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403e98 jne jne +0x20 */
    if (((u32)cc_r != 0)) goto L_00403eba;
    /* 00403e9a mov mov.d [0x40a3a4], esi */
    { u32 _ea = (0x40a3a4u);
    M32(_ea) = (r_esi);
    }
    /* 00403ea0 push push 0x4053dc */
    r_esp -= 4; MX32(r_esp) = (0x4053dcu);
    /* 00403ea5 push push 0x4053d0 */
    r_esp -= 4; MX32(r_esp) = (0x4053d0u);
    /* 00403eaa call call +0x613 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403eafu;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x7d }; XCALLDK(0x4044c2u, xf_004044c2, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403eafu; }
    /* 00403eaf pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403eb0 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403eb1 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403eb3 je je +0xb */
    if (((u32)cc_r == 0)) goto L_00403ec0;
    /* 00403eb5 jmp jmp +0x12e */
    goto L_00403fe8;
L_00403eba:
    /* 00403eba mov mov.d [0x40a060], esi */
    { u32 _ea = (0x40a060u);
    M32(_ea) = (r_esi);
    }
L_00403ec0:
    /* 00403ec0 mov mov.d eax, [0x40a3a4] */
    { u32 _ea = (0x40a3a4u);
    r_eax = (M32(_ea));
    }
    /* 00403ec5 cmp cmp eax, esi */
    { u32 _a = (r_eax), _b = (r_esi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403ec7 jne jne +0x1b */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403ee4;
    /* 00403ec9 push push 0x4053cc */
    r_esp -= 4; MX32(r_esp) = (0x4053ccu);
    /* 00403ece push push 0x4053c4 */
    r_esp -= 4; MX32(r_esp) = (0x4053c4u);
    /* 00403ed3 call call +0x5e4 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ed8u;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x7d }; XCALLDK(0x4044bcu, xf_004044bc, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ed8u; }
    /* 00403ed8 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403ed9 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403eda mov mov.d [0x40a3a4], 2 */
    { u32 _ea = (0x40a3a4u);
    M32(_ea) = (0x2u);
    }
L_00403ee4:
    /* 00403ee4 test test ebx, ebx */
    { u32 _a = (r_ebx), _b = (r_ebx), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403ee6 jne jne +0x8 */
    if (((u32)cc_r != 0)) goto L_00403ef0;
    /* 00403ee8 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00403ee9 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00403eea call call.d [0x405090] */
    { u32 _ea = (0x405090u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ef0u;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x3f }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ef0u; }
    }
L_00403ef0:
    /* 00403ef0 cmp cmp.d [0x40a3b4], 0 */
    { u32 _ea = (0x40a3b4u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403ef7 je je +0x1b */
    if (((u32)cc_a == (u32)cc_b)) goto L_00403f14;
    /* 00403ef9 push push 0x40a3b4 */
    r_esp -= 4; MX32(r_esp) = (0x40a3b4u);
    /* 00403efe call call +0x4fd */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403f03u;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x19 }; XCALLRDK(0x404400u, xd_00404400, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 00403f03 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403f04 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403f06 je je +0xc */
    if (((u32)cc_r == 0)) goto L_00403f14;
    /* 00403f08 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403f0a push push 2 */
    r_esp -= 4; MX32(r_esp) = (0x2u);
    /* 00403f0c push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403f0e call call.d [0x40a3b4] */
    { u32 _ea = (0x40a3b4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403f14u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x1a }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403f14u; }
    }
L_00403f14:
    /* 00403f14 mov mov.d eax, [0x405098] */
    { u32 _ea = (0x405098u);
    r_eax = (M32(_ea));
    }
    /* 00403f19 mov mov.d esi, [eax] */
    { u32 _ea = (r_eax);
    r_esi = (M32(_ea));
    }
L_00403f1b:
    /* 00403f1b mov mov.d [ebp - 0x20], esi */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    MX32(_ea) = (r_esi);
    }
    /* 00403f1e mov mov.b al, [esi] */
    { u32 _ea = (r_esi);
    SET8L(r_eax, M8(_ea));
    }
    /* 00403f20 cmp cmp al, 0x20 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403f22 ja ja +0x4c */
    if (((u8)cc_a > (u8)cc_b)) goto L_00403f70;
    /* 00403f24 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403f26 je je +0x6 */
    if (((u8)cc_r == 0)) goto L_00403f2e;
    /* 00403f28 cmp cmp.d [ebp - 0x1c], 0 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403f2c jne jne +0x42 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403f70;
L_00403f2e:
    /* 00403f2e mov mov.b al, [esi] */
    { u32 _ea = (r_esi);
    SET8L(r_eax, M8(_ea));
    }
    /* 00403f30 test test al, al */
    { u32 _a = ((r_eax & 0xffu)), _b = ((r_eax & 0xffu)), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403f32 je je +0xa */
    if (((u8)cc_r == 0)) goto L_00403f3e;
    /* 00403f34 cmp cmp al, 0x20 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0x20u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403f36 ja ja +0x6 */
    if (((u8)cc_a > (u8)cc_b)) goto L_00403f3e;
    /* 00403f38 inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
    /* 00403f39 mov mov.d [ebp - 0x20], esi */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    MX32(_ea) = (r_esi);
    }
    /* 00403f3c jmp jmp -0x10 */
    goto L_00403f2e;
L_00403f3e:
    /* 00403f3e test test.b [ebp - 0x3c], 1 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x3cu;
    { u32 _a = (MX8(_ea)), _b = (0x1u), _r = (_a & _b);
      cc_r = _r; 
    }
    }
    /* 00403f42 je je +0x6 */
    if (((u8)cc_r == 0)) goto L_00403f4a;
    /* 00403f44 movzx movzx.w eax, [ebp - 0x38] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x38u;
    r_eax = (MX16(_ea));
    }
    /* 00403f48 jmp jmp +0x3 */
    goto L_00403f4d;
L_00403f4a:
    /* 00403f4a push push 0xa */
    r_esp -= 4; MX32(r_esp) = (0xau);
    /* 00403f4c pop pop eax */
    { u32 _v = MX32(r_esp); r_esp += 4; r_eax = (_v); }
L_00403f4d:
    /* 00403f4d push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403f4e push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00403f4f push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 00403f51 push push 0x400000 */
    r_esp -= 4; MX32(r_esp) = (0x400000u);
    /* 00403f56 call call -0x5cb */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403f5bu;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x33 }; XCALLDK(0x403990u, xf_00403990, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403f5bu; }
    /* 00403f5b mov mov.d [0x40a05c], eax */
    { u32 _ea = (0x40a05cu);
    M32(_ea) = (r_eax);
    }
    /* 00403f60 cmp cmp.d [0x40a050], 0 */
    { u32 _ea = (0x40a050u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403f67 jne jne +0x5b */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403fc4;
    /* 00403f69 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403f6a call call.d [0x4050c0] */
    { u32 _ea = (0x4050c0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403f70u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x3b }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403f70u; }
    }
L_00403f70:
    /* 00403f70 cmp cmp al, 0x22 */
    { u32 _a = ((r_eax & 0xffu)), _b = (0x22u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00403f72 jne jne +0xb */
    if (((u8)cc_a != (u8)cc_b)) goto L_00403f7f;
    /* 00403f74 xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 00403f76 cmp cmp.d [ebp - 0x1c], ecx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    { u32 _a = (MX32(_ea)), _b = (r_ecx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403f79 sete sete cl */
    SET8L(r_ecx, (u32)(((u32)cc_a == (u32)cc_b)));
    /* 00403f7c mov mov.d [ebp - 0x1c], ecx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    MX32(_ea) = (r_ecx);
    }
L_00403f7f:
    /* 00403f7f movzx movzx eax, al */
    r_eax = ((r_eax & 0xffu));
    /* 00403f82 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403f83 call call.d [0x40509c] */
    { u32 _ea = (0x40509cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403f89u;
    { enum { x_sm_ = 0x2b, x_fm_ = 0x39 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403f89u; }
    }
    /* 00403f89 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403f8a test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00403f8c je je +0x4 */
    if (((u32)cc_r == 0)) goto L_00403f92;
    /* 00403f8e inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
    /* 00403f8f mov mov.d [ebp - 0x20], esi */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    MX32(_ea) = (r_esi);
    }
L_00403f92:
    /* 00403f92 inc inc esi */
    { u32 _a = (r_esi), _r = _a + 1; r_esi = (_r); }
    /* 00403f93 jmp jmp -0x7a */
    goto L_00403f1b;
L_00403fc4:
    /* 00403fc4 cmp cmp.d [0x40a060], 0 */
    { u32 _ea = (0x40a060u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403fcb jne jne +0x6 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403fd3;
    /* 00403fcd call call.d [0x4050a8] */
    { u32 _ea = (0x4050a8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403fd3u;
    { enum { x_sm_ = 0x22, x_fm_ = 0x32 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403fd3u; }
    }
L_00403fd3:
    /* 00403fd3 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00403fda mov mov.d eax, [0x40a05c] */
    { u32 _ea = (0x40a05cu);
    r_eax = (M32(_ea));
    }
    /* 00403fdf jmp jmp +0x13 */
    goto L_00403ff4;
L_00403fe8:
    /* 00403fe8 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00403fef mov mov eax, 0xff */
    r_eax = (0xffu);
L_00403ff4:
    /* 00403ff4 call call +0x514 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ff9u;
    { enum { x_sm_ = 0x23, x_fm_ = 0x0 }; XCALLDK(0x40450du, xf_0040450d, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ff9u; }
    /* 00403ff9 ret ret */
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403f95 ---- */
void XRC_CC xf_0040436c(XCtx *c);
void XRC_CC xf_00403f95(XCtx *c);
XRC_THUNK(00403f95)
void XRC_CC xf_00403f95(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403f95u)
    /* 00403f95 mov mov.d eax, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 00403f98 mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 00403f9a mov mov.d ecx, [ecx] */
    { u32 _ea = (r_ecx);
    r_ecx = (M32(_ea));
    }
    /* 00403f9c mov mov.d [ebp - 0x24], ecx */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    MX32(_ea) = (r_ecx);
    }
    /* 00403f9f push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403fa0 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00403fa1 call call +0x3c6 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403fa6u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALLDK(0x40436cu, xf_0040436c, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403fa6u; }
    /* 00403fa6 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403fa7 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00403fa8 ret ret */
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403fa9 ---- */
void XRC_CC xf_0040450d(XCtx *c);
void XRC_CC xf_00403fa9(XCtx *c);
XRC_THUNK(00403fa9)
void XRC_CC xf_00403fa9(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403fa9u)
    /* 00403fa9 mov mov.d esp, [ebp - 0x18] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    r_esp = (u32)(MX32(_ea));
    }
    /* 00403fac mov mov.d eax, [ebp - 0x24] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    r_eax = (MX32(_ea));
    }
    /* 00403faf mov mov.d [0x40a05c], eax */
    { u32 _ea = (0x40a05cu);
    M32(_ea) = (r_eax);
    }
    /* 00403fb4 cmp cmp.d [0x40a050], 0 */
    { u32 _ea = (0x40a050u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403fbb jne jne +0x7 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403fc4;
    /* 00403fbd push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00403fbe call call.d [0x4050a4] */
    { u32 _ea = (0x4050a4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403fc4u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403fc4u; }
    }
L_00403fc4:
    /* 00403fc4 cmp cmp.d [0x40a060], 0 */
    { u32 _ea = (0x40a060u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00403fcb jne jne +0x6 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00403fd3;
    /* 00403fcd call call.d [0x4050a8] */
    { u32 _ea = (0x4050a8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403fd3u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403fd3u; }
    }
L_00403fd3:
    /* 00403fd3 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00403fda mov mov.d eax, [0x40a05c] */
    { u32 _ea = (0x40a05cu);
    r_eax = (M32(_ea));
    }
    /* 00403fdf jmp jmp +0x13 */
    goto L_00403ff4;
L_00403ff4:
    /* 00403ff4 call call +0x514 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ff9u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALLDK(0x40450du, xf_0040450d, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ff9u; }
    /* 00403ff9 ret ret */
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403fe1 ---- */
void XRC_CC xf_00403fe1(XCtx *c);
u32 XRC_CC xd_00403fe1(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00403fe1)
void XRC_CC xf_00403fe1(XCtx *c) XRC_DWRAP(00403fe1, 0x0u)
u32 XRC_CC xd_00403fe1(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x403fe1u)
    /* 00403fe1 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00403fe3 inc inc eax */
    { u32 _a = (r_eax), _r = _a + 1; r_eax = (_r); }
    /* 00403fe4 ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00403fe5 ---- */
void XRC_CC xf_0040450d(XCtx *c);
void XRC_CC xf_00403fe5(XCtx *c);
XRC_THUNK(00403fe5)
void XRC_CC xf_00403fe5(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403fe5u)
    /* 00403fe5 mov mov.d esp, [ebp - 0x18] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    r_esp = (u32)(MX32(_ea));
    }
    /* 00403fe8 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00403fef mov mov eax, 0xff */
    r_eax = (0xffu);
    /* 00403ff4 call call +0x514 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x403ff9u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x0 }; XCALLDK(0x40450du, xf_0040450d, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x403ff9u; }
    /* 00403ff9 ret ret */
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00403ffa ---- */
void XRC_CC xf_00404323(XCtx *c);
u32 XRC_CC xd_0040456d(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_0040456d(XCtx *c);
void XRC_CC xf_00404544(XCtx *c);
void XRC_CC xf_00403ffa(XCtx *c);
XRC_THUNK(00403ffa)
void XRC_CC xf_00403ffa(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x403ffau)
    /* 00403ffa cmp cmp.w [0x400000], 0x5a4d */
    { u32 _ea = (0x400000u);
    { u32 _a = (M16(_ea)), _b = (0x5a4du), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404003 je je +0x4 */
    if (((u16)cc_a == (u16)cc_b)) goto L_00404009;
L_00404005:
    /* 00404005 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00404007 jmp jmp +0x51 */
    goto L_0040405a;
L_00404009:
    /* 00404009 mov mov.d eax, [0x40003c] */
    { u32 _ea = (0x40003cu);
    r_eax = (M32(_ea));
    }
    /* 0040400e cmp cmp.d [eax + 0x400000], 0x4550 */
    { u32 _ea = (r_eax + 0x400000u);
    { u32 _a = (M32(_ea)), _b = (0x4550u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404018 jne jne -0x15 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00404005;
    /* 0040401a movzx movzx.w ecx, [eax + 0x400018] */
    { u32 _ea = (r_eax + 0x400018u);
    r_ecx = (M16(_ea));
    }
    /* 00404021 cmp cmp ecx, 0x10b */
    { u32 _a = (r_ecx), _b = (0x10bu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404027 je je +0x1b */
    if (((u32)cc_a == (u32)cc_b)) goto L_00404044;
    /* 00404029 cmp cmp ecx, 0x20b */
    { u32 _a = (r_ecx), _b = (0x20bu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040402f jne jne -0x2c */
    if (((u32)cc_a != (u32)cc_b)) goto L_00404005;
    /* 00404031 cmp cmp.d [eax + 0x400084], 0xe */
    { u32 _ea = (r_eax + 0x400084u);
    { u32 _a = (M32(_ea)), _b = (0xeu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404038 jbe jbe -0x35 */
    if (((u32)cc_a <= (u32)cc_b)) goto L_00404005;
    /* 0040403a xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 0040403c cmp cmp.d [eax + 0x4000f8], ecx */
    { u32 _ea = (r_eax + 0x4000f8u);
    { u32 _a = (M32(_ea)), _b = (r_ecx), _r = (_a - _b);
      cc_op = CC_SUB; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
    }
    }
    /* 00404042 jmp jmp +0x11 */
    goto L_00404055;
L_00404044:
    /* 00404044 cmp cmp.d [eax + 0x400074], 0xe */
    { u32 _ea = (r_eax + 0x400074u);
    { u32 _a = (M32(_ea)), _b = (0xeu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040404b jbe jbe -0x48 */
    if (((u32)cc_a <= (u32)cc_b)) goto L_00404005;
    /* 0040404d xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 0040404f cmp cmp.d [eax + 0x4000e8], ecx */
    { u32 _ea = (r_eax + 0x4000e8u);
    { u32 _a = (M32(_ea)), _b = (r_ecx), _r = (_a - _b);
      cc_op = CC_SUB; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
    }
    }
L_00404055:
    /* 00404055 setne setne cl */
    SET8L(r_ecx, (u32)(xcond(5, cf, xcc(cc_op, cc_sz, cc_a, cc_b, cc_r))));
    /* 00404058 mov mov eax, ecx */
    r_eax = (r_ecx);
L_0040405a:
    /* 0040405a push push 2 */
    r_esp -= 4; MX32(r_esp) = (0x2u);
    /* 0040405c mov mov.d [0x40a050], eax */
    { u32 _ea = (0x40a050u);
    M32(_ea) = (r_eax);
    }
    /* 00404061 call call.d [0x4050e8] */
    { u32 _ea = (0x4050e8u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404067u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404067u; }
    }
    /* 00404067 push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 00404069 call call.d [0x4050e4] */
    { u32 _ea = (0x4050e4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40406fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40406fu; }
    }
    /* 0040406f pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404070 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404071 mov mov.d [0x40a3ac], eax */
    { u32 _ea = (0x40a3acu);
    M32(_ea) = (r_eax);
    }
    /* 00404076 mov mov.d [0x40a3b0], eax */
    { u32 _ea = (0x40a3b0u);
    M32(_ea) = (r_eax);
    }
    /* 0040407b call call.d [0x4050e0] */
    { u32 _ea = (0x4050e0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404081u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404081u; }
    }
    /* 00404081 mov mov.d ecx, [0x40a39c] */
    { u32 _ea = (0x40a39cu);
    r_ecx = (M32(_ea));
    }
    /* 00404087 mov mov.d [eax], ecx */
    { u32 _ea = (r_eax);
    M32(_ea) = (r_ecx);
    }
    /* 00404089 call call.d [0x4050dc] */
    { u32 _ea = (0x4050dcu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40408fu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40408fu; }
    }
    /* 0040408f mov mov.d ecx, [0x40a398] */
    { u32 _ea = (0x40a398u);
    r_ecx = (M32(_ea));
    }
    /* 00404095 mov mov.d [eax], ecx */
    { u32 _ea = (r_eax);
    M32(_ea) = (r_ecx);
    }
    /* 00404097 mov mov.d eax, [0x4050d8] */
    { u32 _ea = (0x4050d8u);
    r_eax = (M32(_ea));
    }
    /* 0040409c mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 0040409e mov mov.d [0x40a3a0], eax */
    { u32 _ea = (0x40a3a0u);
    M32(_ea) = (r_eax);
    }
    /* 004040a3 call call +0x27b */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040a8u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x6 }; XCALLDK(0x404323u, xf_00404323, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4040a8u; }
    /* 004040a8 call call +0x4c0 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040adu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x3 }; XCALLRDK(0x40456du, xd_0040456d, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 004040ad cmp cmp.d [0x40a01c], 0 */
    { u32 _ea = (0x40a01cu);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004040b4 jne jne +0xc */
    if (((u32)cc_a != (u32)cc_b)) goto L_004040c2;
    /* 004040b6 push push 0x40456d */
    r_esp -= 4; MX32(r_esp) = (0x40456du);
    /* 004040bb call call.d [0x4050d4] */
    { u32 _ea = (0x4050d4u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040c1u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4040c1u; }
    }
    /* 004040c1 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
L_004040c2:
    /* 004040c2 call call +0x47d */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040c7u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x3 }; XCALLDK(0x404544u, xf_00404544, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4040c7u; }
    /* 004040c7 cmp cmp.d [0x40a018], -1 */
    { u32 _ea = (0x40a018u);
    { u32 _a = (M32(_ea)), _b = (0xffffffffu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004040ce jne jne +0x9 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004040d9;
    /* 004040d0 push push -1 */
    r_esp -= 4; MX32(r_esp) = (0xffffffffu);
    /* 004040d2 call call.d [0x4050d0] */
    { u32 _ea = (0x4050d0u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040d8u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4040d8u; }
    }
    /* 004040d8 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
L_004040d9:
    /* 004040d9 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004040db ret ret */
    { enum { x_sm_ = 0x3, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 004040dc ---- */
u32 XRC_CC xd_00404570(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00404570(XCtx *c);
void XRC_CC xf_00403e1b(XCtx *c);
void XRC_CC xf_004040dc(XCtx *c);
XRC_THUNK(004040dc)
void XRC_CC xf_004040dc(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4040dcu)
    /* 004040dc call call +0x48f */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4040e1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XCALLRDK(0x404570u, xd_00404570, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 004040e1 jmp jmp -0x2cb */
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALLDK(0x403e1bu, xf_00403e1b, 15);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
}

/* ---- 004040e6 ---- */
void XRC_CC xf_00404604(XCtx *c);
void XRC_CC xf_00404604(XCtx *c);
void XRC_CC xf_004040e6(XCtx *c);
u32 XRC_CC xd_004040e6(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(004040e6)
void XRC_CC xf_004040e6(XCtx *c) XRC_DWRAP(004040e6, 0x0u)
u32 XRC_CC xd_004040e6(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x4040e6u)
    /* 004040e6 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 004040e7 mov mov ebp, esp */
    r_ebp = (r_esp);
    /* 004040e9 sub sub esp, 0x328 */
    { u32 _a = (r_esp), _b = (0x328u), _r = (_a - _b);
      cc_op = CC_SUB; cc_sz = 4; cc_a = _a; cc_b = _b; cc_r = _r;
      cf = xcf_sub(4, _a, _b);
      r_esp = (_r);
    }
    /* 004040ef mov mov.d [0x40a170], eax */
    { u32 _ea = (0x40a170u);
    M32(_ea) = (r_eax);
    }
    /* 004040f4 mov mov.d [0x40a16c], ecx */
    { u32 _ea = (0x40a16cu);
    M32(_ea) = (r_ecx);
    }
    /* 004040fa mov mov.d [0x40a168], edx */
    { u32 _ea = (0x40a168u);
    M32(_ea) = (r_edx);
    }
    /* 00404100 mov mov.d [0x40a164], ebx */
    { u32 _ea = (0x40a164u);
    M32(_ea) = (r_ebx);
    }
    /* 00404106 mov mov.d [0x40a160], esi */
    { u32 _ea = (0x40a160u);
    M32(_ea) = (r_esi);
    }
    /* 0040410c mov mov.d [0x40a15c], edi */
    { u32 _ea = (0x40a15cu);
    M32(_ea) = (r_edi);
    }
    /* 00404112 mov mov.w [0x40a188], ss */
    { u32 _ea = (0x40a188u);
    M16(_ea) = (0x2bu);
    }
    /* 00404119 mov mov.w [0x40a17c], cs */
    { u32 _ea = (0x40a17cu);
    M16(_ea) = (0x23u);
    }
    /* 00404120 mov mov.w [0x40a158], ds */
    { u32 _ea = (0x40a158u);
    M16(_ea) = (0x2bu);
    }
    /* 00404127 mov mov.w [0x40a154], es */
    { u32 _ea = (0x40a154u);
    M16(_ea) = (0x2bu);
    }
    /* 0040412e mov mov.w [0x40a150], fs */
    { u32 _ea = (0x40a150u);
    M16(_ea) = (0x53u);
    }
    /* 00404135 mov mov.w [0x40a14c], gs */
    { u32 _ea = (0x40a14cu);
    M16(_ea) = (0x2bu);
    }
    /* 0040413c pushfd pushfd */
    r_esp -= 4; MX32(r_esp) = xrc_eflags_pack(xcc(cc_op, cc_sz, cc_a, cc_b, cc_r), cf);
    /* 0040413d pop pop.d [0x40a180] */
    { u32 _ea = (0x40a180u);
    { u32 _v = MX32(r_esp); r_esp += 4; M32(_ea) = (_v); }
    }
    /* 00404143 mov mov.d eax, [ebp] */
    { u32 _ea = (r_ebp);
    r_eax = (M32(_ea));
    }
    /* 00404146 mov mov.d [0x40a174], eax */
    { u32 _ea = (0x40a174u);
    M32(_ea) = (r_eax);
    }
    /* 0040414b mov mov.d eax, [ebp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 0040414e mov mov.d [0x40a178], eax */
    { u32 _ea = (0x40a178u);
    M32(_ea) = (r_eax);
    }
    /* 00404153 lea lea eax, [ebp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x8u;
    r_eax = (_ea);
    }
    /* 00404156 mov mov.d [0x40a184], eax */
    { u32 _ea = (0x40a184u);
    M32(_ea) = (r_eax);
    }
    /* 0040415b mov mov.d eax, [ebp - 0x320] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x320u;
    r_eax = (MX32(_ea));
    }
    /* 00404161 mov mov.d [0x40a0c0], 0x10001 */
    { u32 _ea = (0x40a0c0u);
    M32(_ea) = (0x10001u);
    }
    /* 0040416b mov mov.d eax, [0x40a178] */
    { u32 _ea = (0x40a178u);
    r_eax = (M32(_ea));
    }
    /* 00404170 mov mov.d [0x40a074], eax */
    { u32 _ea = (0x40a074u);
    M32(_ea) = (r_eax);
    }
    /* 00404175 mov mov.d [0x40a068], -0x3ffffbf7 */
    { u32 _ea = (0x40a068u);
    M32(_ea) = (0xc0000409u);
    }
    /* 0040417f mov mov.d [0x40a06c], 1 */
    { u32 _ea = (0x40a06cu);
    M32(_ea) = (0x1u);
    }
    /* 00404189 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 0040418e mov mov.d [ebp - 0x328], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x328u;
    MX32(_ea) = (r_eax);
    }
    /* 00404194 mov mov.d eax, [0x40a00c] */
    { u32 _ea = (0x40a00cu);
    r_eax = (M32(_ea));
    }
    /* 00404199 mov mov.d [ebp - 0x324], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x324u;
    MX32(_ea) = (r_eax);
    }
    /* 0040419f call call.d [0x405064] */
    { u32 _ea = (0x405064u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041a5u;
    { enum { x_sm_ = 0x17, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041a5u; }
    }
    /* 004041a5 mov mov.d [0x40a0b8], eax */
    { u32 _ea = (0x40a0b8u);
    M32(_ea) = (r_eax);
    }
    /* 004041aa push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 004041ac call call +0x453 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041b1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404604u, xf_00404604, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041b1u; }
    /* 004041b1 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004041b2 push push 0 */
    r_esp -= 4; MX32(r_esp) = (0x0u);
    /* 004041b4 call call.d [0x405088] */
    { u32 _ea = (0x405088u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041bau;
    { enum { x_sm_ = 0x2, x_fm_ = 0x0 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041bau; }
    }
    /* 004041ba push push 0x405b20 */
    r_esp -= 4; MX32(r_esp) = (0x405b20u);
    /* 004041bf call call.d [0x40506c] */
    { u32 _ea = (0x40506cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041c5u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x2 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041c5u; }
    }
    /* 004041c5 cmp cmp.d [0x40a0b8], 0 */
    { u32 _ea = (0x40a0b8u);
    { u32 _a = (M32(_ea)), _b = (0x0u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004041cc jne jne +0x8 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004041d6;
    /* 004041ce push push 1 */
    r_esp -= 4; MX32(r_esp) = (0x1u);
    /* 004041d0 call call +0x42f */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041d5u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404604u, xf_00404604, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041d5u; }
    /* 004041d5 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
L_004041d6:
    /* 004041d6 push push -0x3ffffbf7 */
    r_esp -= 4; MX32(r_esp) = (0xc0000409u);
    /* 004041db call call.d [0x405070] */
    { u32 _ea = (0x405070u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041e1u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041e1u; }
    }
    /* 004041e1 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004041e2 call call.d [0x405074] */
    { u32 _ea = (0x405074u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4041e8u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x11 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4041e8u; }
    }
    /* 004041e8 leave leave */
    r_esp = r_ebp; r_ebp = MX32(r_esp); r_esp += 4;
    /* 004041e9 ret ret */
    { enum { x_sm_ = 0x10, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 004041f0 ---- */
void XRC_CC xf_004041f0(XCtx *c);
XRC_THUNK(004041f0)
void XRC_CC xf_004041f0(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4041f0u)
    /* 004041f0 push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 004041f1 lea lea ecx, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_ecx = (_ea);
    }
    /* 004041f5 sub sub ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      cf = xcf_sub(4, _a, _b);
      r_ecx = (_r);
    }
    /* 004041f7 sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      r_eax = (_r);
    }
    /* 004041f9 not not eax */
    r_eax = (~(r_eax));
    /* 004041fb and and ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a & _b);
      r_ecx = (_r);
    }
    /* 004041fd mov mov eax, esp */
    r_eax = (r_esp);
    /* 004041ff and and eax, -0x1000 */
    { u32 _a = (r_eax), _b = (0xfffff000u), _r = (_a & _b);
      r_eax = (_r);
    }
L_00404204:
    /* 00404204 cmp cmp ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404206 jb jb +0xa */
    if (((u32)cc_a < (u32)cc_b)) goto L_00404212;
    /* 00404208 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 0040420a pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 0040420b xchg xchg eax, esp */
    { u32 _t = (r_eax); r_eax = (r_esp); r_esp = (_t); }
    /* 0040420c mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 0040420e mov mov.d [esp], eax */
    { u32 _ea = (r_esp);
    M32(_ea) = (r_eax);
    }
    /* 00404211 ret ret */
    XRC_RETURN(0);
L_00404212:
    /* 00404212 sub sub eax, 0x1000 */
    { u32 _a = (r_eax), _b = (0x1000u), _r = (_a - _b);
      r_eax = (_r);
    }
    /* 00404217 test test.d [eax], eax */
    { u32 _ea = (r_eax);
    { u32 _a = (M32(_ea)), _b = (r_eax), _r = (_a & _b);
      (void)_r;
    }
    }
    /* 00404219 jmp jmp -0x17 */
    goto L_00404204;
}

/* ---- 0040421b ---- */
void XRC_CC xf_0040460a(XCtx *c);
void XRC_CC xf_0040421b(XCtx *c);
XRC_THUNK(0040421b)
void XRC_CC xf_0040421b(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40421bu)
    /* 0040421b mov mov.d eax, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 0040421f mov mov.d eax, [eax] */
    { u32 _ea = (r_eax);
    r_eax = (M32(_ea));
    }
    /* 00404221 cmp cmp.d [eax], -0x1f928c9d */
    { u32 _ea = (r_eax);
    { u32 _a = (M32(_ea)), _b = (0xe06d7363u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404227 jne jne +0x2a */
    if (((u32)cc_a != (u32)cc_b)) goto L_00404253;
    /* 00404229 cmp cmp.d [eax + 0x10], 3 */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x10u;
    { u32 _a = (MX32(_ea)), _b = (0x3u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 0040422d jne jne +0x24 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00404253;
    /* 0040422f mov mov.d eax, [eax + 0x14] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 00404232 cmp cmp eax, 0x19930520 */
    { u32 _a = (r_eax), _b = (0x19930520u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404237 je je +0x15 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040424e;
    /* 00404239 cmp cmp eax, 0x19930521 */
    { u32 _a = (r_eax), _b = (0x19930521u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040423e je je +0xe */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040424e;
    /* 00404240 cmp cmp eax, 0x19930522 */
    { u32 _a = (r_eax), _b = (0x19930522u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404245 je je +0x7 */
    if (((u32)cc_a == (u32)cc_b)) goto L_0040424e;
    /* 00404247 cmp cmp eax, 0x1994000 */
    { u32 _a = (r_eax), _b = (0x1994000u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040424c jne jne +0x5 */
    if (((u32)cc_a != (u32)cc_b)) goto L_00404253;
L_0040424e:
    /* 0040424e call call +0x3b7 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404253u;
    { enum { x_sm_ = 0x1, x_fm_ = 0x1 }; XCALLDK(0x40460au, xf_0040460a, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404253u; }
L_00404253:
    /* 00404253 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00404255 ret ret 4 */
    { enum { x_sm_ = 0x1, x_fm_ = 0x7f }; XRC_RETURN(4); }
}

/* ---- 00404258 ---- */
void XRC_CC xf_00404258(XCtx *c);
XRC_THUNK(00404258)
void XRC_CC xf_00404258(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404258u)
    /* 00404258 push push 0x40421b */
    r_esp -= 4; MX32(r_esp) = (0x40421bu);
    /* 0040425d call call.d [0x405088] */
    { u32 _ea = (0x405088u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404263u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404263u; }
    }
    /* 00404263 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00404265 ret ret */
    { enum { x_sm_ = 0x1, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404266 ---- */
void XRC_CC xf_00404266(XCtx *c);
XRC_THUNK(00404266)
void XRC_CC xf_00404266(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404266u)
    /* 00404266 jmp jmp.d [0x405114] */
    { u32 _ea = (0x405114u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 0040426c ---- */
void XRC_CC xf_004044c8(XCtx *c);
void XRC_CC xf_0040461c(XCtx *c);
void XRC_CC xf_00404616(XCtx *c);
void XRC_CC xf_00404308(XCtx *c);
void XRC_CC xf_0040450d(XCtx *c);
void XRC_CC xf_0040426c(XCtx *c);
XRC_THUNK(0040426c)
void XRC_CC xf_0040426c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40426cu)
    /* 0040426c push push 0x14 */
    r_esp -= 4; MX32(r_esp) = (0x14u);
    /* 0040426e push push 0x405be0 */
    r_esp -= 4; MX32(r_esp) = (0x405be0u);
    /* 00404273 call call +0x250 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404278u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x4044c8u, xf_004044c8, 8); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404278u; }
    /* 00404278 push push.d [0x40a3b0] */
    { u32 _ea = (0x40a3b0u);
    r_esp -= 4; MX32(r_esp) = (M32(_ea));
    }
    /* 0040427e mov mov.d esi, [0x405104] */
    { u32 _ea = (0x405104u);
    r_esi = (M32(_ea));
    }
    /* 00404284 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404286u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x31 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404286u; }
    /* 00404286 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404287 mov mov.d [ebp - 0x1c], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    MX32(_ea) = (r_eax);
    }
    /* 0040428a cmp cmp eax, -1 */
    { u32 _a = (r_eax), _b = (0xffffffffu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040428d jne jne +0xc */
    if (((u32)cc_a != (u32)cc_b)) goto L_0040429b;
    /* 0040428f push push.d [ebp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x8u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 00404292 call call.d [0x405100] */
    { u32 _ea = (0x405100u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404298u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x31 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404298u; }
    }
    /* 00404298 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404299 jmp jmp +0x67 */
    goto L_00404302;
L_0040429b:
    /* 0040429b push push 8 */
    r_esp -= 4; MX32(r_esp) = (0x8u);
    /* 0040429d call call +0x37a */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042a2u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x30 }; XCALLDK(0x40461cu, xf_0040461c, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042a2u; }
    /* 004042a2 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004042a3 and and.d [ebp - 0x4], 0 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a & _b);
      MX32(_ea) = (_r);
    }
    }
    /* 004042a7 push push.d [0x40a3b0] */
    { u32 _ea = (0x40a3b0u);
    r_esp -= 4; MX32(r_esp) = (M32(_ea));
    }
    /* 004042ad call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042afu;
    { enum { x_sm_ = 0x2, x_fm_ = 0x31 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042afu; }
    /* 004042af mov mov.d [ebp - 0x1c], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    MX32(_ea) = (r_eax);
    }
    /* 004042b2 push push.d [0x40a3ac] */
    { u32 _ea = (0x40a3acu);
    r_esp -= 4; MX32(r_esp) = (M32(_ea));
    }
    /* 004042b8 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042bau;
    { enum { x_sm_ = 0x0, x_fm_ = 0x11 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042bau; }
    /* 004042ba pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004042bb pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004042bc mov mov.d [ebp - 0x20], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    MX32(_ea) = (r_eax);
    }
    /* 004042bf lea lea eax, [ebp - 0x20] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    r_eax = (_ea);
    }
    /* 004042c2 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004042c3 lea lea eax, [ebp - 0x1c] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    r_eax = (_ea);
    }
    /* 004042c6 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004042c7 push push.d [ebp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x8u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 004042ca mov mov.d esi, [0x4050e4] */
    { u32 _ea = (0x4050e4u);
    r_esi = (M32(_ea));
    }
    /* 004042d0 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042d2u;
    { enum { x_sm_ = 0x23, x_fm_ = 0x31 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042d2u; }
    /* 004042d2 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004042d3 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004042d4 call call +0x33d */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042d9u;
    { enum { x_sm_ = 0x2, x_fm_ = 0x31 }; XCALLDK(0x404616u, xf_00404616, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042d9u; }
    /* 004042d9 mov mov.d [ebp - 0x24], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    MX32(_ea) = (r_eax);
    }
    /* 004042dc push push.d [ebp - 0x1c] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x1cu;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 004042df call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042e1u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x31 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042e1u; }
    /* 004042e1 mov mov.d [0x40a3b0], eax */
    { u32 _ea = (0x40a3b0u);
    M32(_ea) = (r_eax);
    }
    /* 004042e6 push push.d [ebp - 0x20] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x20u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 004042e9 call call esi */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042ebu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x11 }; XCALL(r_esi); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042ebu; }
    /* 004042eb add add esp, 0x14 */
    r_esp += 0x14u;
    /* 004042ee mov mov.d [0x40a3ac], eax */
    { u32 _ea = (0x40a3acu);
    M32(_ea) = (r_eax);
    }
    /* 004042f3 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 004042fa call call +0x9 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4042ffu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x12 }; XCALLDK(0x404308u, xf_00404308, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4042ffu; }
    /* 004042ff mov mov.d eax, [ebp - 0x24] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x24u;
    r_eax = (MX32(_ea));
    }
L_00404302:
    /* 00404302 call call +0x206 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404307u;
    { enum { x_sm_ = 0x3, x_fm_ = 0x0 }; XCALLDK(0x40450du, xf_0040450d, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404307u; }
    /* 00404307 ret ret */
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404308 ---- */
void XRC_CC xf_00404610(XCtx *c);
void XRC_CC xf_00404308(XCtx *c);
XRC_THUNK(00404308)
void XRC_CC xf_00404308(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404308u)
    /* 00404308 push push 8 */
    r_esp -= 4; MX32(r_esp) = (0x8u);
    /* 0040430a call call +0x301 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40430fu;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404610u, xf_00404610, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40430fu; }
    /* 0040430f pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404310 ret ret */
    { enum { x_sm_ = 0x2, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404311 ---- */
void XRC_CC xf_0040426c(XCtx *c);
void XRC_CC xf_00404311(XCtx *c);
XRC_THUNK(00404311)
void XRC_CC xf_00404311(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404311u)
    /* 00404311 push push.d [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 00404315 call call -0xae */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40431au;
    { enum { x_sm_ = 0x0, x_fm_ = 0x1 }; XCALLDK(0x40426cu, xf_0040426c, 15); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40431au; }
    /* 0040431a neg neg eax */
    { u32 _a = 0, _b = (r_eax), _r = (u32)(0 - _b); cf = (_b & xcc_mask(4)) != 0; r_eax = (_r); }
    /* 0040431c sbb sbb eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a - _b - cf);
      r_eax = (_r);
    }
    /* 0040431e neg neg eax */
    { u32 _a = 0, _b = (r_eax), _r = (u32)(0 - _b); r_eax = (_r); }
    /* 00404320 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404321 dec dec eax */
    { u32 _a = (r_eax), _r = _a - 1; r_eax = (_r); }
    /* 00404322 ret ret */
    { enum { x_sm_ = 0x3, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404323 ---- */
void XRC_CC xf_00404323(XCtx *c);
XRC_THUNK(00404323)
void XRC_CC xf_00404323(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404323u)
    /* 00404323 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404324 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00404325 mov mov eax, 0x405ba8 */
    r_eax = (0x405ba8u);
    /* 0040432a mov mov edi, 0x405ba8 */
    r_edi = (0x405ba8u);
    /* 0040432f cmp cmp eax, edi */
    { u32 _a = (r_eax), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404331 mov mov esi, eax */
    r_esi = (r_eax);
    /* 00404333 jae jae +0xf */
    if (((u32)cc_a >= (u32)cc_b)) goto L_00404344;
L_00404335:
    /* 00404335 mov mov.d eax, [esi] */
    { u32 _ea = (r_esi);
    r_eax = (M32(_ea));
    }
    /* 00404337 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00404339 je je +0x2 */
    if (((u32)cc_r == 0)) goto L_0040433d;
    /* 0040433b call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40433du;
    { enum { x_sm_ = 0x61, x_fm_ = 0x61 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x40433du; }
L_0040433d:
    /* 0040433d add add esi, 4 */
    { u32 _a = (r_esi), _b = (0x4u), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00404340 cmp cmp esi, edi */
    { u32 _a = (r_esi), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404342 jb jb -0xf */
    if (((u32)cc_a < (u32)cc_b)) goto L_00404335;
L_00404344:
    /* 00404344 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00404345 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00404346 ret ret */
    { enum { x_sm_ = 0x61, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404347 ---- */
void XRC_CC xf_00404347(XCtx *c);
XRC_THUNK(00404347)
void XRC_CC xf_00404347(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404347u)
    /* 00404347 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404348 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00404349 mov mov eax, 0x405bb0 */
    r_eax = (0x405bb0u);
    /* 0040434e mov mov edi, 0x405bb0 */
    r_edi = (0x405bb0u);
    /* 00404353 cmp cmp eax, edi */
    { u32 _a = (r_eax), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404355 mov mov esi, eax */
    r_esi = (r_eax);
    /* 00404357 jae jae +0xf */
    if (((u32)cc_a >= (u32)cc_b)) goto L_00404368;
L_00404359:
    /* 00404359 mov mov.d eax, [esi] */
    { u32 _ea = (r_esi);
    r_eax = (M32(_ea));
    }
    /* 0040435b test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040435d je je +0x2 */
    if (((u32)cc_r == 0)) goto L_00404361;
    /* 0040435f call call eax */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404361u;
    { enum { x_sm_ = 0x61, x_fm_ = 0x61 }; XCALL(r_eax); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404361u; }
L_00404361:
    /* 00404361 add add esi, 4 */
    { u32 _a = (r_esi), _b = (0x4u), _r = (_a + _b);
      r_esi = (_r);
    }
    /* 00404364 cmp cmp esi, edi */
    { u32 _a = (r_esi), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404366 jb jb -0xf */
    if (((u32)cc_a < (u32)cc_b)) goto L_00404359;
L_00404368:
    /* 00404368 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00404369 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0040436a ret ret */
    { enum { x_sm_ = 0x61, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 0040436c ---- */
void XRC_CC xf_0040436c(XCtx *c);
XRC_THUNK(0040436c)
void XRC_CC xf_0040436c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40436cu)
    /* 0040436c jmp jmp.d [0x4050a0] */
    { u32 _ea = (0x4050a0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00404380 ---- */
void XRC_CC xf_00404380(XCtx *c);
u32 XRC_CC xd_00404380(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00404380)
void XRC_CC xf_00404380(XCtx *c) XRC_DWRAP(00404380, 0x0u)
u32 XRC_CC xd_00404380(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x404380u)
    /* 00404380 mov mov.d ecx, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_ecx = (MX32(_ea));
    }
    /* 00404384 cmp cmp.w [ecx], 0x5a4d */
    { u32 _ea = (r_ecx);
    { u32 _a = (M16(_ea)), _b = (0x5a4du), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404389 je je +0x3 */
    if (((u16)cc_a == (u16)cc_b)) goto L_0040438e;
L_0040438b:
    /* 0040438b xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040438d ret ret */
    XRC_RETURN_D(0);
L_0040438e:
    /* 0040438e mov mov.d eax, [ecx + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x3cu;
    r_eax = (MX32(_ea));
    }
    /* 00404391 add add eax, ecx */
    { u32 _a = (r_eax), _b = (r_ecx), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 00404393 cmp cmp.d [eax], 0x4550 */
    { u32 _ea = (r_eax);
    { u32 _a = (M32(_ea)), _b = (0x4550u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 00404399 jne jne -0x10 */
    if (((u32)cc_a != (u32)cc_b)) goto L_0040438b;
    /* 0040439b xor xor ecx, ecx */
    { u32 _a = (r_ecx), _b = (r_ecx), _r = (_a ^ _b);
      r_ecx = (_r);
    }
    /* 0040439d cmp cmp.w [eax + 0x18], 0x10b */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x18u;
    { u32 _a = (MX16(_ea)), _b = (0x10bu), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    }
    /* 004043a3 sete sete cl */
    SET8L(r_ecx, (u32)(((u16)cc_a == (u16)cc_b)));
    /* 004043a6 mov mov eax, ecx */
    r_eax = (r_ecx);
    /* 004043a8 ret ret */
    XRC_RETURN_D(0);
}

/* ---- 004043b0 ---- */
void XRC_CC xf_004043b0(XCtx *c);
u32 XRC_CC xd_004043b0(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(004043b0)
void XRC_CC xf_004043b0(XCtx *c) XRC_DWRAP(004043b0, 0x0u)
u32 XRC_CC xd_004043b0(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x4043b0u)
    /* 004043b0 mov mov.d eax, [esp + 0x4] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 004043b4 mov mov.d ecx, [eax + 0x3c] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x3cu;
    r_ecx = (MX32(_ea));
    }
    /* 004043b7 add add ecx, eax */
    { u32 _a = (r_ecx), _b = (r_eax), _r = (_a + _b);
      r_ecx = (_r);
    }
    /* 004043b9 movzx movzx.w eax, [ecx + 0x14] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x14u;
    r_eax = (MX16(_ea));
    }
    /* 004043bd push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004043be push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004043bf movzx movzx.w esi, [ecx + 0x6] */
    { XEA_T _ea = (XEA_T)(r_ecx) + 0x6u;
    r_esi = (MX16(_ea));
    }
    /* 004043c3 xor xor edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a ^ _b);
      r_edx = (_r);
    }
    /* 004043c5 test test esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004043c7 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004043c8 lea lea eax, [eax + ecx + 0x18] */
    { XEA_T _ea = (XEA_T)((u32)(r_eax + r_ecx)) + 0x18u;
    r_eax = (_ea);
    }
    /* 004043cc jbe jbe +0x1e */
    if (((u32)cc_r == 0)) goto L_004043ec;
    /* 004043ce mov mov.d edi, [esp + 0x14] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x14u;
    r_edi = (MX32(_ea));
    }
L_004043d2:
    /* 004043d2 mov mov.d ecx, [eax + 0xc] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0xcu;
    r_ecx = (MX32(_ea));
    }
    /* 004043d5 cmp cmp edi, ecx */
    { u32 _a = (r_edi), _b = (r_ecx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004043d7 jb jb +0x9 */
    if (((u32)cc_a < (u32)cc_b)) goto L_004043e2;
    /* 004043d9 mov mov.d ebx, [eax + 0x8] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x8u;
    r_ebx = (MX32(_ea));
    }
    /* 004043dc add add ebx, ecx */
    { u32 _a = (r_ebx), _b = (r_ecx), _r = (_a + _b);
      r_ebx = (_r);
    }
    /* 004043de cmp cmp edi, ebx */
    { u32 _a = (r_edi), _b = (r_ebx), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004043e0 jb jb +0xc */
    if (((u32)cc_a < (u32)cc_b)) goto L_004043ee;
L_004043e2:
    /* 004043e2 add add edx, 1 */
    { u32 _a = (r_edx), _b = (0x1u), _r = (_a + _b);
      r_edx = (_r);
    }
    /* 004043e5 add add eax, 0x28 */
    { u32 _a = (r_eax), _b = (0x28u), _r = (_a + _b);
      r_eax = (_r);
    }
    /* 004043e8 cmp cmp edx, esi */
    { u32 _a = (r_edx), _b = (r_esi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004043ea jb jb -0x1a */
    if (((u32)cc_a < (u32)cc_b)) goto L_004043d2;
L_004043ec:
    /* 004043ec xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
L_004043ee:
    /* 004043ee pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 004043ef pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004043f0 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 004043f1 ret ret */
    { enum { x_sm_ = 0x6f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00404400 ---- */
u32 XRC_CC xd_00404380(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_00404380(XCtx *c);
u32 XRC_CC xd_004043b0(XCtx *c, XEA_T e, u32 x_c, u32 x_d); void XRC_CC xf_004043b0(XCtx *c);
void XRC_CC xf_00404400(XCtx *c);
u32 XRC_CC xd_00404400(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00404400)
void XRC_CC xf_00404400(XCtx *c) XRC_DWRAP(00404400, 0x0u)
u32 XRC_CC xd_00404400(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x404400u)
    /* 00404400 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00404401 mov mov ebp, esp */
    r_ebp = (r_esp);
    /* 00404403 push push -2 */
    r_esp -= 4; MX32(r_esp) = (0xfffffffeu);
    /* 00404405 push push 0x405c00 */
    r_esp -= 4; MX32(r_esp) = (0x405c00u);
    /* 0040440a push push 0x404521 */
    r_esp -= 4; MX32(r_esp) = (0x404521u);
    /* 0040440f mov mov.d eax, [0x0] */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    r_eax = (M32(_ea));
    }
    /* 00404415 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00404416 sub sub esp, 8 */
    r_esp -= 0x8u;
    /* 00404419 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 0040441a push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040441b push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 0040441c mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 00404421 xor xor.d [ebp - 0x8], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a ^ _b);
      MX32(_ea) = (_r);
    }
    }
    /* 00404424 xor xor eax, ebp */
    { u32 _a = (r_eax), _b = (r_ebp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 00404426 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00404427 lea lea eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_eax = (_ea);
    }
    /* 0040442a mov mov.d [0x0], eax */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_eax);
    }
    /* 00404430 mov mov.d [ebp - 0x18], esp */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    MX32(_ea) = (r_esp);
    }
    /* 00404433 mov mov.d [ebp - 0x4], 0 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0x0u);
    }
    /* 0040443a push push 0x400000 */
    r_esp -= 4; MX32(r_esp) = (0x400000u);
    /* 0040443f call call -0xc4 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404444u;
    { enum { x_sm_ = 0x17, x_fm_ = 0x17 }; XCALLRDK(0x404380u, xd_00404380, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 00404444 add add esp, 4 */
    r_esp += 0x4u;
    /* 00404447 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00404449 je je +0x55 */
    if (((u32)cc_r == 0)) goto L_004044a0;
    /* 0040444b mov mov.d eax, [ebp + 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) + 0x8u;
    r_eax = (MX32(_ea));
    }
    /* 0040444e sub sub eax, 0x400000 */
    { u32 _a = (r_eax), _b = (0x400000u), _r = (_a - _b);
      r_eax = (_r);
    }
    /* 00404453 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 00404454 push push 0x400000 */
    r_esp -= 4; MX32(r_esp) = (0x400000u);
    /* 00404459 call call -0xae */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x40445eu;
    { enum { x_sm_ = 0x1, x_fm_ = 0x15 }; XCALLRDK(0x4043b0u, xd_004043b0, 256); }
    r_esp = x_s_ + 0x0u; }
    /* 0040445e add add esp, 8 */
    r_esp += 0x8u;
    /* 00404461 test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00404463 je je +0x3b */
    if (((u32)cc_r == 0)) goto L_004044a0;
    /* 00404465 mov mov.d eax, [eax + 0x24] */
    { XEA_T _ea = (XEA_T)(r_eax) + 0x24u;
    r_eax = (MX32(_ea));
    }
    /* 00404468 shr shr eax, 0x1f */
    { u32 _a = (r_eax), _n = (0x1fu) & 31; if (_n) { u32 _r = ((_a & xcc_mask(4)) >> _n);  r_eax = (_r); } }
    /* 0040446b not not eax */
    r_eax = (~(r_eax));
    /* 0040446d and and eax, 1 */
    { u32 _a = (r_eax), _b = (0x1u), _r = (_a & _b);
      r_eax = (_r);
    }
    /* 00404470 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00404477 mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 0040447a mov mov.d [0x0], ecx */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_ecx);
    }
    /* 00404481 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404482 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00404483 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 00404484 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00404485 mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 00404487 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 00404488 ret ret */
    { enum { x_sm_ = 0x7b, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
L_004044a0:
    /* 004044a0 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 004044a7 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004044a9 mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 004044ac mov mov.d [0x0], ecx */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_ecx);
    }
    /* 004044b3 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004044b4 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 004044b5 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004044b6 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 004044b7 mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 004044b9 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 004044ba ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00404489 ---- */
void XRC_CC xf_00404489(XCtx *c);
u32 XRC_CC xd_00404489(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00404489)
void XRC_CC xf_00404489(XCtx *c) XRC_DWRAP(00404489, 0x0u)
u32 XRC_CC xd_00404489(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x404489u)
    /* 00404489 mov mov.d eax, [ebp - 0x14] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x14u;
    r_eax = (MX32(_ea));
    }
    /* 0040448c mov mov.d ecx, [eax] */
    { u32 _ea = (r_eax);
    r_ecx = (M32(_ea));
    }
    /* 0040448e mov mov.d eax, [ecx] */
    { u32 _ea = (r_ecx);
    r_eax = (M32(_ea));
    }
    /* 00404490 xor xor edx, edx */
    { u32 _a = (r_edx), _b = (r_edx), _r = (_a ^ _b);
      r_edx = (_r);
    }
    /* 00404492 cmp cmp eax, -0x3ffffffb */
    { u32 _a = (r_eax), _b = (0xc0000005u), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 00404497 sete sete dl */
    SET8L(r_edx, (u32)(((u32)cc_a == (u32)cc_b)));
    /* 0040449a mov mov eax, edx */
    r_eax = (r_edx);
    /* 0040449c ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 0040449d ---- */
void XRC_CC xf_0040449d(XCtx *c);
XRC_THUNK(0040449d)
void XRC_CC xf_0040449d(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40449du)
    /* 0040449d mov mov.d esp, [ebp - 0x18] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    r_esp = (u32)(MX32(_ea));
    }
    /* 004044a0 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 004044a7 xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004044a9 mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 004044ac mov mov.d [0x0], ecx */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_ecx);
    }
    /* 004044b3 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 004044b4 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 004044b5 pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 004044b6 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 004044b7 mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 004044b9 pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 004044ba ret ret */
    { enum { x_sm_ = 0x7b, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 004044bc ---- */
void XRC_CC xf_004044bc(XCtx *c);
XRC_THUNK(004044bc)
void XRC_CC xf_004044bc(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4044bcu)
    /* 004044bc jmp jmp.d [0x4050b0] */
    { u32 _ea = (0x4050b0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 004044c2 ---- */
void XRC_CC xf_004044c2(XCtx *c);
XRC_THUNK(004044c2)
void XRC_CC xf_004044c2(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4044c2u)
    /* 004044c2 jmp jmp.d [0x405118] */
    { u32 _ea = (0x405118u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 004044c8 ---- */
void XRC_CC xf_004044c8(XCtx *c);
XRC_THUNK(004044c8)
void XRC_CC xf_004044c8(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x4044c8u)
    /* 004044c8 push push 0x404521 */
    r_esp -= 4; MX32(r_esp) = (0x404521u);
    /* 004044cd push push.d [0x0] */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    r_esp -= 4; MX32(r_esp) = (M32(_ea));
    }
    /* 004044d4 mov mov.d eax, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_eax = (MX32(_ea));
    }
    /* 004044d8 mov mov.d [esp + 0x10], ebp */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    MX32(_ea) = (r_ebp);
    }
    /* 004044dc lea lea ebp, [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_ebp = (_ea);
    }
    /* 004044e0 sub sub esp, eax */
    { u32 _a = (r_esp), _b = (r_eax), _r = (_a - _b);
      r_esp = (_r);
    }
    /* 004044e2 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 004044e3 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004044e4 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 004044e5 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 004044ea xor xor.d [ebp - 0x4], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    { u32 _a = (MX32(_ea)), _b = (r_eax), _r = (_a ^ _b);
      MX32(_ea) = (_r);
    }
    }
    /* 004044ed xor xor eax, ebp */
    { u32 _a = (r_eax), _b = (r_ebp), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 004044ef push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004044f0 mov mov.d [ebp - 0x18], esp */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x18u;
    MX32(_ea) = (r_esp);
    }
    /* 004044f3 push push.d [ebp - 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 004044f6 mov mov.d eax, [ebp - 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    r_eax = (MX32(_ea));
    }
    /* 004044f9 mov mov.d [ebp - 0x4], -2 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    MX32(_ea) = (0xfffffffeu);
    }
    /* 00404500 mov mov.d [ebp - 0x8], eax */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    MX32(_ea) = (r_eax);
    }
    /* 00404503 lea lea eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_eax = (_ea);
    }
    /* 00404506 mov mov.d [0x0], eax */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_eax);
    }
    /* 0040450c ret ret */
    { enum { x_sm_ = 0x11, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 0040450d ---- */
void XRC_CC xf_0040450d(XCtx *c);
XRC_THUNK(0040450d)
void XRC_CC xf_0040450d(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40450du)
    /* 0040450d mov mov.d ecx, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_ecx = (MX32(_ea));
    }
    /* 00404510 mov mov.d [0x0], ecx */
    { u32 _ea = (XRC_SEG_FS + (0x0u));
    M32(_ea) = (r_ecx);
    }
    /* 00404517 pop pop ecx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ecx = (_v); }
    /* 00404518 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00404519 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 0040451a pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0040451b pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 0040451c mov mov esp, ebp */
    r_esp = (r_ebp);
    /* 0040451e pop pop ebp */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebp = (_v); }
    /* 0040451f push push ecx */
    r_esp -= 4; MX32(r_esp) = (r_ecx);
    /* 00404520 ret ret */
    { enum { x_sm_ = 0x7a, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404521 ---- */
void XRC_CC xf_00404622(XCtx *c);
void XRC_CC xf_00404521(XCtx *c);
XRC_THUNK(00404521)
void XRC_CC xf_00404521(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404521u)
    /* 00404521 push push.d [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 00404525 push push.d [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 00404529 push push.d [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 0040452d push push.d [esp + 0x10] */
    { XEA_T _ea = (XEA_T)(r_esp) + 0x10u;
    r_esp -= 4; MX32(r_esp) = (MX32(_ea));
    }
    /* 00404531 push push 0x403d88 */
    r_esp -= 4; MX32(r_esp) = (0x403d88u);
    /* 00404536 push push 0x40a008 */
    r_esp -= 4; MX32(r_esp) = (0x40a008u);
    /* 0040453b call call +0xe2 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404540u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404622u, xf_00404622, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404540u; }
    /* 00404540 add add esp, 0x18 */
    r_esp += 0x18u;
    /* 00404543 ret ret */
    { enum { x_sm_ = 0x0, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 00404544 ---- */
void XRC_CC xf_0040462e(XCtx *c);
void XRC_CC xf_00404628(XCtx *c);
void XRC_CC xf_00404544(XCtx *c);
XRC_THUNK(00404544)
void XRC_CC xf_00404544(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404544u)
    /* 00404544 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404545 push push 0x30000 */
    r_esp -= 4; MX32(r_esp) = (0x30000u);
    /* 0040454a push push 0x10000 */
    r_esp -= 4; MX32(r_esp) = (0x10000u);
    /* 0040454f xor xor esi, esi */
    { u32 _a = (r_esi), _b = (r_esi), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 00404551 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404552 call call +0xd7 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404557u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x21 }; XCALLDK(0x40462eu, xf_0040462e, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404557u; }
    /* 00404557 add add esp, 0xc */
    r_esp += 0xcu;
    /* 0040455a test test eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 0040455c je je +0xd */
    if (((u32)cc_r == 0)) goto L_0040456b;
    /* 0040455e push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 0040455f push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404560 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404561 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404562 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 00404563 call call +0xc0 */
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x404568u;
    { enum { x_sm_ = 0x0, x_fm_ = 0x0 }; XCALLDK(0x404628u, xf_00404628, 0); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x404568u; }
    /* 00404568 add add esp, 0x14 */
    r_esp += 0x14u;
L_0040456b:
    /* 0040456b pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
    /* 0040456c ret ret */
    { enum { x_sm_ = 0x20, x_fm_ = 0x7f }; XRC_RETURN(0); }
}

/* ---- 0040456d ---- */
void XRC_CC xf_0040456d(XCtx *c);
u32 XRC_CC xd_0040456d(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(0040456d)
void XRC_CC xf_0040456d(XCtx *c) XRC_DWRAP(0040456d, 0x0u)
u32 XRC_CC xd_0040456d(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x40456du)
    /* 0040456d xor xor eax, eax */
    { u32 _a = (r_eax), _b = (r_eax), _r = (_a ^ _b);
      r_eax = (_r);
    }
    /* 0040456f ret ret */
    { enum { x_sm_ = 0x7, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00404570 ---- */
void XRC_CC xf_00404570(XCtx *c);
u32 XRC_CC xd_00404570(XCtx *c, XEA_T e, u32 x_c, u32 x_d);
XRC_THUNK(00404570)
void XRC_CC xf_00404570(XCtx *c) XRC_DWRAP(00404570, 0x0u)
u32 XRC_CC xd_00404570(XCtx *c, XEA_T e, u32 x_c, u32 x_d) {
    u32 r_eax = c->eax, r_ecx = x_c, r_edx = x_d, r_ebx = c->ebx;
    XEA_T r_esp = e, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    u32 cc_a = 0, cc_b = 0, cc_r = 0, cf = 0; u8 cc_op = 0, cc_sz = 4;
    XRC_LOCALS
    XRC_PROLOGUE_D
    XRC_FN_ENTER(0x404570u)
    /* 00404570 push push ebp */
    r_esp -= 4; MX32(r_esp) = (r_ebp);
    /* 00404571 mov mov ebp, esp */
    r_ebp = (r_esp);
    /* 00404573 sub sub esp, 0x10 */
    r_esp -= 0x10u;
    /* 00404576 mov mov.d eax, [0x40a008] */
    { u32 _ea = (0x40a008u);
    r_eax = (M32(_ea));
    }
    /* 0040457b and and.d [ebp - 0x8], 0 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a & _b);
      MX32(_ea) = (_r);
    }
    }
    /* 0040457f and and.d [ebp - 0x4], 0 */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    { u32 _a = (MX32(_ea)), _b = (0x0u), _r = (_a & _b);
      MX32(_ea) = (_r);
    }
    }
    /* 00404583 push push ebx */
    r_esp -= 4; MX32(r_esp) = (r_ebx);
    /* 00404584 push push edi */
    r_esp -= 4; MX32(r_esp) = (r_edi);
    /* 00404585 mov mov edi, -0x44bf19b2 */
    r_edi = (0xbb40e64eu);
    /* 0040458a cmp cmp eax, edi */
    { u32 _a = (r_eax), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 0040458c mov mov ebx, -0x10000 */
    r_ebx = (0xffff0000u);
    /* 00404591 je je +0xd */
    if (((u32)cc_a == (u32)cc_b)) goto L_004045a0;
    /* 00404593 test test ebx, eax */
    { u32 _a = (r_ebx), _b = (r_eax), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 00404595 je je +0x9 */
    if (((u32)cc_r == 0)) goto L_004045a0;
    /* 00404597 not not eax */
    r_eax = (~(r_eax));
    /* 00404599 mov mov.d [0x40a00c], eax */
    { u32 _ea = (0x40a00cu);
    M32(_ea) = (r_eax);
    }
    /* 0040459e jmp jmp +0x60 */
    goto L_00404600;
L_004045a0:
    /* 004045a0 push push esi */
    r_esp -= 4; MX32(r_esp) = (r_esi);
    /* 004045a1 lea lea eax, [ebp - 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    r_eax = (_ea);
    }
    /* 004045a4 push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004045a5 call call.d [0x405068] */
    { u32 _ea = (0x405068u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4045abu;
    { enum { x_sm_ = 0x5f, x_fm_ = 0x10 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4045abu; }
    }
    /* 004045ab mov mov.d esi, [ebp - 0x4] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x4u;
    r_esi = (MX32(_ea));
    }
    /* 004045ae xor xor.d esi, [ebp - 0x8] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x8u;
    { u32 _a = (r_esi), _b = (MX32(_ea)), _r = (_a ^ _b);
      r_esi = (_r);
    }
    }
    /* 004045b1 call call.d [0x405054] */
    { u32 _ea = (0x405054u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4045b7u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4045b7u; }
    }
    /* 004045b7 xor xor esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 004045b9 call call.d [0x405058] */
    { u32 _ea = (0x405058u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4045bfu;
    { enum { x_sm_ = 0x20, x_fm_ = 0x21 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4045bfu; }
    }
    /* 004045bf xor xor esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 004045c1 call call.d [0x40505c] */
    { u32 _ea = (0x40505cu);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4045c7u;
    { enum { x_sm_ = 0x20, x_fm_ = 0x31 }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4045c7u; }
    }
    /* 004045c7 xor xor esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 004045c9 lea lea eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    r_eax = (_ea);
    }
    /* 004045cc push push eax */
    r_esp -= 4; MX32(r_esp) = (r_eax);
    /* 004045cd call call.d [0x405060] */
    { u32 _ea = (0x405060u);
    { XEA_T x_s_ = r_esp;
    x_ra_ = 0x4045d3u;
    { enum { x_sm_ = 0x21, x_fm_ = 0x7e }; XCALL(M32(_ea)); }
    if (r_esp >= x_s_) MX32(x_s_ - 4) = 0x4045d3u; }
    }
    /* 004045d3 mov mov.d eax, [ebp - 0xc] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0xcu;
    r_eax = (MX32(_ea));
    }
    /* 004045d6 xor xor.d eax, [ebp - 0x10] */
    { XEA_T _ea = (XEA_T)(r_ebp) - 0x10u;
    { u32 _a = (r_eax), _b = (MX32(_ea)), _r = (_a ^ _b);
      r_eax = (_r);
    }
    }
    /* 004045d9 xor xor esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a ^ _b);
      r_esi = (_r);
    }
    /* 004045db cmp cmp esi, edi */
    { u32 _a = (r_esi), _b = (r_edi), _r = (_a - _b);
      cc_a = _a; cc_b = _b; 
      (void)_r;
    }
    /* 004045dd jne jne +0x7 */
    if (((u32)cc_a != (u32)cc_b)) goto L_004045e6;
    /* 004045df mov mov esi, -0x44bf19b1 */
    r_esi = (0xbb40e64fu);
    /* 004045e4 jmp jmp +0xb */
    goto L_004045f1;
L_004045e6:
    /* 004045e6 test test ebx, esi */
    { u32 _a = (r_ebx), _b = (r_esi), _r = (_a & _b);
      cc_r = _r; 
    }
    /* 004045e8 jne jne +0x7 */
    if (((u32)cc_r != 0)) goto L_004045f1;
    /* 004045ea mov mov eax, esi */
    r_eax = (r_esi);
    /* 004045ec shl shl eax, 0x10 */
    { u32 _a = (r_eax), _n = (0x10u) & 31; if (_n) { u32 _r = (_a << _n);  r_eax = (_r); } }
    /* 004045ef or or esi, eax */
    { u32 _a = (r_esi), _b = (r_eax), _r = (_a | _b);
      r_esi = (_r);
    }
L_004045f1:
    /* 004045f1 mov mov.d [0x40a008], esi */
    { u32 _ea = (0x40a008u);
    M32(_ea) = (r_esi);
    }
    /* 004045f7 not not esi */
    r_esi = (~(r_esi));
    /* 004045f9 mov mov.d [0x40a00c], esi */
    { u32 _ea = (0x40a00cu);
    M32(_ea) = (r_esi);
    }
    /* 004045ff pop pop esi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_esi = (_v); }
L_00404600:
    /* 00404600 pop pop edi */
    { u32 _v = MX32(r_esp); r_esp += 4; r_edi = (_v); }
    /* 00404601 pop pop ebx */
    { u32 _v = MX32(r_esp); r_esp += 4; r_ebx = (_v); }
    /* 00404602 leave leave */
    r_esp = r_ebp; r_ebp = MX32(r_esp); r_esp += 4;
    /* 00404603 ret ret */
    { enum { x_sm_ = 0x7f, x_fm_ = 0x7f }; XRC_RETURN_D(0); }
}

/* ---- 00404604 ---- */
void XRC_CC xf_00404604(XCtx *c);
XRC_THUNK(00404604)
void XRC_CC xf_00404604(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404604u)
    /* 00404604 jmp jmp.d [0x4050ec] */
    { u32 _ea = (0x4050ecu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 0040460a ---- */
void XRC_CC xf_0040460a(XCtx *c);
XRC_THUNK(0040460a)
void XRC_CC xf_0040460a(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40460au)
    /* 0040460a jmp jmp.d [0x4050f0] */
    { u32 _ea = (0x4050f0u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00404610 ---- */
void XRC_CC xf_00404610(XCtx *c);
XRC_THUNK(00404610)
void XRC_CC xf_00404610(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404610u)
    /* 00404610 jmp jmp.d [0x4050f4] */
    { u32 _ea = (0x4050f4u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00404616 ---- */
void XRC_CC xf_00404616(XCtx *c);
XRC_THUNK(00404616)
void XRC_CC xf_00404616(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404616u)
    /* 00404616 jmp jmp.d [0x4050f8] */
    { u32 _ea = (0x4050f8u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 0040461c ---- */
void XRC_CC xf_0040461c(XCtx *c);
XRC_THUNK(0040461c)
void XRC_CC xf_0040461c(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40461cu)
    /* 0040461c jmp jmp.d [0x4050fc] */
    { u32 _ea = (0x4050fcu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00404622 ---- */
void XRC_CC xf_00404622(XCtx *c);
XRC_THUNK(00404622)
void XRC_CC xf_00404622(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404622u)
    /* 00404622 jmp jmp.d [0x405108] */
    { u32 _ea = (0x405108u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 00404628 ---- */
void XRC_CC xf_00404628(XCtx *c);
XRC_THUNK(00404628)
void XRC_CC xf_00404628(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x404628u)
    /* 00404628 jmp jmp.d [0x40510c] */
    { u32 _ea = (0x40510cu);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}

/* ---- 0040462e ---- */
void XRC_CC xf_0040462e(XCtx *c);
XRC_THUNK(0040462e)
void XRC_CC xf_0040462e(XCtx *c) {
    u32 r_eax = c->eax, r_ecx = c->ecx, r_edx = c->edx, r_ebx = c->ebx;
    XEA_T r_esp = c->esp, r_ebp = c->ebp; u32 r_esi = c->esi, r_edi = c->edi;
    XRC_LOCALS
    XRC_PROLOGUE
    XRC_FN_ENTER(0x40462eu)
    /* 0040462e jmp jmp.d [0x405110] */
    { u32 _ea = (0x405110u);
    { u32 _t = M32(_ea);
    { u32 x_ip_ = MX32(r_esp); r_esp += 4;
    x_ra_ = x_ip_;
    XCALL(_t);
    r_esp -= 4; MX32(r_esp) = x_ip_; }
    XRC_RETURN(0);
    }
    }
}
