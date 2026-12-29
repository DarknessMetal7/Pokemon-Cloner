#ifndef LOGO_EFEITO_H
#define LOGO_EFEITO_H
/* Efeito da logo Team Darkness Metal (pedido do Guigo em
 * 2026-12-29): nao aparece do nada. Fade-in suave (30
 * quadros), zoom sutil centrado de 95,8% ate no maximo
 * 100% (nunca corta a logo), leve pulso de brilho no meio
 * e fade-out (24 quadros), junto do riff aprovado.
 * Pular/HOME sai do laco e corta som e efeito na hora. */
static inline float logo_efeito_escala(int quadro) {
    float entrada = quadro < 45 ? quadro / 45.0f : 1.0f;
    int pulso = quadro % 48;
    float escala;
    entrada = entrada * entrada * (3.0f - 2.0f * entrada);
    escala = 0.958f + 0.040f * entrada;
    if (quadro >= 45)
        escala += 0.002f * (pulso < 24 ? pulso / 24.0f
                                       : (48 - pulso) / 24.0f);
    return escala > 1.0f ? 1.0f : escala;
}
static inline int logo_efeito_alfa(int quadro) {
    float p;
    if (quadro < 30) {
        p = 1.0f - quadro / 30.0f;
        return (int)(255.0f * p * p);
    }
    if (quadro >= 120) {
        p = (quadro - 120) / 23.0f;
        if (p > 1.0f) p = 1.0f;
        return (int)(255.0f * p * p);
    }
    return 0;
}
static inline int logo_efeito_brilho(int quadro) {
    int pulso;
    if (quadro < 30 || quadro >= 120) return 0;
    pulso = quadro % 48;
    return (int)(20.0f * (pulso < 24 ? pulso / 24.0f
                                     : (48 - pulso) / 24.0f));
}
#endif
