#ifndef __TurnBanner_H__
#define __TurnBanner_H__

#include <raylib.h>
#include <stdbool.h>

/**
 * Banner de troca de turno: uma faixa escura abre no meio da tela (Animation) e o texto
 * (TextObject, com onda por letra) entra deslizando pela esquerda, fica parado e sai pela direita.
 */
typedef void* TurnBanner;

/** @param font Fonte TrueType do jogo (Game_GetFont); pode ser NULL para usar a fonte padrao. */
TurnBanner Banner_Init(Font* font);

/** Inicia a animacao com o texto e a cor de destaque informados. */
void Banner_Show(TurnBanner banner, const char* text, Color accent);

/** true enquanto a animacao esta' rodando (entrada, pausa ou saida). */
bool Banner_IsPlaying(TurnBanner banner);

void Banner_Update(TurnBanner banner, float deltaTime);

void Banner_Draw(TurnBanner banner, float deltaTime);

void Banner_Free(TurnBanner banner);

#endif
