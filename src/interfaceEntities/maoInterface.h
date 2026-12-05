#ifndef __MaoInterface_H__
#define __MaoInterface_H__

#include <raylib.h>
#include <stdbool.h>

#include <lista.h>

#include "campoInterface.h"

typedef void* Hand;

/**
 * @brief Cria a interface da mao do jogador: um leque de cartas desenhado na area informada.
 * @param area Area da tela onde o leque e' centralizado (a base das cartas fica na parte de baixo).
 * @param mao Lista de Carta (logica) da mao do jogador (getMaoJogador()). A lista nao e' copiada.
 * @param field Campo onde as cartas serao jogadas ao serem arrastadas para ele.
 */
Hand Hand_Init(Rectangle area, Lista mao, Field field);

/** Liga/desliga a interacao (so' e' possivel jogar cartas durante o turno do jogador). */
void Hand_SetInteractive(Hand hand, bool interactive);

/** Hover, arrastar para o campo e animacao do leque. Chamar uma vez por frame. */
void Hand_Update(Hand hand, float deltaTime);

void Hand_Draw(Hand hand);

void Hand_Free(Hand hand);

#endif
