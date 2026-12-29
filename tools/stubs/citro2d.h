/* Stub mínimo de citro2d SÓ para checagem de sintaxe no PC
 * (gcc -fsyntax-only). NÃO é a header real do devkitARM. */
#pragma once

#include <3ds.h>

#define C2D_DEFAULT_MAX_OBJECTS 4096
#define C2D_WithColor 1

typedef struct {
    float width;
    float height;
    float left;
    float top;
    float right;
    float bottom;
} Tex3DS_SubTexture;

typedef struct C2D_TextBuf_s *C2D_TextBuf;
typedef struct { int dummy; } C2D_Text;
typedef struct { C3D_Tex *tex; Tex3DS_SubTexture *subtex; } C2D_Image;
typedef struct C2D_SpriteSheet_s *C2D_SpriteSheet;

static inline u32 C2D_Color32(u8 r, u8 g, u8 b, u8 a) {
    return ((u32)a << 24) | ((u32)b << 16) | ((u32)g << 8) | (u32)r;
}

void C2D_Init(size_t maxObjects);
void C2D_Fini(void);
void C2D_Prepare(void);
C3D_RenderTarget *C2D_CreateScreenTarget(int screen, int side);
void C2D_TargetClear(C3D_RenderTarget *target, u32 color);
void C2D_SceneBegin(C3D_RenderTarget *target);
C2D_TextBuf C2D_TextBufNew(size_t size);
void C2D_TextBufDelete(C2D_TextBuf buf);
void C2D_TextBufClear(C2D_TextBuf buf);
void C2D_TextParse(C2D_Text *text, C2D_TextBuf buf, const char *str);
void C2D_TextOptimize(C2D_Text *text);
void C2D_DrawText(const C2D_Text *text, unsigned int flags, float x, float y, float z, float scaleX, float scaleY, u32 color);
/* Dimensoes do texto ja parseado (citro2d, <citro2d/text.h>) — o app
 * usa para centralizar nomes e dimensionar as pilulas de tipo. */
void C2D_TextGetDimensions(const C2D_Text *text, float scaleX, float scaleY, float *outWidth, float *outHeight);
C2D_SpriteSheet C2D_SpriteSheetLoadFromMem(const void *mem, size_t size);
C2D_SpriteSheet C2D_SpriteSheetLoad(const char *path); /* sprites do SD (source/main.c) */
void C2D_SpriteSheetFree(C2D_SpriteSheet sheet);
size_t C2D_SpriteSheetCount(C2D_SpriteSheet sheet);
C2D_Image C2D_SpriteSheetGetImage(C2D_SpriteSheet sheet, size_t index);
void C2D_DrawImageAt(C2D_Image img, float x, float y, float z, const void *params, float scaleX, float scaleY);
void C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 color);
void C2D_DrawCircleSolid(float x, float y, float z, float radius, u32 color);
