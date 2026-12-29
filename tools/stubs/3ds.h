/* Stubs mínimos de libctru/citro2d SÓ para checagem de sintaxe no PC
 * (gcc -fsyntax-only). NÃO são as headers reais do devkitARM e NÃO
 * servem para compilar o app de verdade — o build real é o GitHub
 * Actions (ver .github/workflows/build.yml). */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef s32 Result;
typedef u32 Handle;

#define BIT(n) (1U << (n))
#define KEY_A BIT(0)
#define KEY_B BIT(1)
#define KEY_SELECT BIT(2)
#define KEY_START BIT(3)
#define KEY_DRIGHT BIT(4)
#define KEY_DLEFT BIT(5)
#define KEY_DUP BIT(6)
#define KEY_DDOWN BIT(7)
#define KEY_R BIT(8)
#define KEY_L BIT(9)
#define KEY_X BIT(10)
#define KEY_Y BIT(11)
#define KEY_ZL BIT(14)
#define KEY_ZR BIT(15)
#define KEY_TOUCH BIT(20)
#define KEY_CSTICK_RIGHT BIT(24)
#define KEY_CSTICK_LEFT BIT(25)
#define KEY_CSTICK_UP BIT(26)
#define KEY_CSTICK_DOWN BIT(27)
#define KEY_CPAD_RIGHT BIT(28)
#define KEY_CPAD_LEFT BIT(29)
#define KEY_CPAD_UP BIT(30)
#define KEY_CPAD_DOWN BIT(31)

#define GFX_TOP 0
#define GFX_BOTTOM 1
#define GFX_LEFT 0
#define GFX_RIGHT 1

#define C3D_DEFAULT_CMDBUF_SIZE 0x40000
#define C3D_FRAME_SYNCDRAW 1

#define GPU_RGBA8 0
/* GPU_TEXTURE_FILTER_PARAM (libctru, <3ds/gpu/enums.h>): filtro de
 * textura do C3D_TexSetFilter. NEAREST = vizinho mais proximo,
 * LINEAR = interpolacao bilinear (minificacao suave). */
#define GPU_NEAREST 0
#define GPU_LINEAR 1

typedef struct { void *data; u16 width; u16 height; } C3D_Tex;
typedef struct { void *ptr; } C3D_RenderTarget;

void gfxInitDefault(void);
void gfxExit(void);
int aptMainLoop(void);
void aptJumpToHomeMenu(void);
void hidScanInput(void);
u32 hidKeysDown(void);
u32 hidKeysHeld(void); /* usado por source/main.c (repeticao do D-pad) */

/* Tela tatil (libctru, <3ds/services/hid.h>): hidTouchRead devolve a
 * posicao do toque na tela de baixo (0-319, 0-239). KEY_TOUCH em
 * hidKeysDown() marca o inicio de um toque (borda de descida) —
 * o padrao do ClickButton do PKSM (edge-triggered). */
typedef struct {
    s16 px;
    s16 py;
} touchPosition;
void hidTouchRead(touchPosition* pos);

/* Circle Pad (libctru, <3ds/services/hid.h>): hidCircleRead devolve
 * o deslocamento do analogico, dx/dy em -156..156 (0 = centro).
 * O app usa limiar + repeticao controlada (ver source/main.c). */
typedef struct {
    s16 dx;
    s16 dy;
} circlePosition;
void hidCircleRead(circlePosition* pos);
void gspWaitForVBlank(void);
int romfsInit(void);
void romfsExit(void);
u64 svcGetSystemTick(void);

/* Threads e memoria linear (libctru) — usados por source/audio.c. */
typedef Handle Thread;
typedef void (*ThreadFunc)(void*);
Thread threadCreate(ThreadFunc entrypoint, void* arg, u32 stack_size,
                    int prio, int core_id, bool detached);
Result threadJoin(Thread thread, u64 timeout_ns);
void threadFree(Thread thread);
void svcSleepThread(s64 ns);
void* linearAlloc(size_t size);
void linearFree(void* mem);
/* Cache do DSP (libctru, <3ds/services/dsp.h>): usado por
 * source/audio.c apos encher cada buffer do NDSP. */
void DSP_FlushDataCache(const void* addr, u32 size);
void linearFree(void* mem);
void C3D_Init(size_t cmdBufSize);
void C3D_Fini(void);
void C3D_FrameBegin(int flags);
void C3D_FrameEnd(u32 flags);
void C3D_FrameSync(void);
void C3D_RenderTargetDelete(C3D_RenderTarget *target);
int C3D_TexInit(C3D_Tex *tex, u16 width, u16 height, int fmt);
void C3D_TexSetFilter(C3D_Tex *tex, int magFilter, int minFilter);
void C3D_TexDelete(C3D_Tex *tex);
void C3D_TexFlush(C3D_Tex *tex);

/* NDSP: na libctru real o <3ds.h> ja inclui estes headers;
 * o stub faz igual p/ source/logo_som.c. */
#include <3ds/ndsp/ndsp.h>
#include <3ds/ndsp/channel.h>
