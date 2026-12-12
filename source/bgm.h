#ifndef BGM_H
#define BGM_H
/* Musica de fundo do Cloner ("espiao sombrio", escolha do Guigo
 * 2026-12-12): romfs:/bgm.wav, 22050 Hz mono 16 bits, loop NDSP.
 * Falha silenciosa: sem DSP/arquivo, o app segue sem som — nunca
 * bloqueia a tela nem toca na logica de save/clone. */
void bgm_init(void); /* chamar DEPOIS do romfsInit() */
void bgm_exit(void); /* chamar ANTES do romfsExit() */
#endif
