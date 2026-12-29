#ifndef LOGO_SOM_H
#define LOGO_SOM_H
/* Riff oficial da logo Team Darkness Metal (aprovado pelo Guigo
 * em 2026-12-29), tocado junto da logo e antes da UI/BGM.
 * logo_som_parar() corta na hora ao pular/HOME e sempre roda
 * antes da BGM iniciar (sem sobreposicao). Falha de audio e
 * silenciosa: nunca impede o app de abrir. */
void logo_som_tocar(void);
void logo_som_parar(void);
#endif
