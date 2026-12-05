#ifndef __CampoInterface_H__
#define __CampoInterface_H__

#include <raylib.h>
#include <stdbool.h>

#include <lista.h>
#include <types.h>
#include <utils.h>

typedef void* Field;

typedef enum CurrentFieldScale{
    MINIMIZEDFIELD = 0,
    MEDIANIZEDFIELD = 1,
    MAXIMIZEDFIELD = 2
} CurrentFieldScale;

/**
 * @brief Inicializa uma estrutura de Field (campo).
 * @param rect Retangulo de dimensoes para o campo.
 * @param txr Textura ja' carregada na memo'ria para o background do campo (opcional).
 * @return Retorna um ponteiro para a estrutura de campo.
 */
Field Field_Init(Rectangle rect, Texture2D txr, int maxItems);

Rectangle Field_GetRect(Field field);

int Field_GetId(Field field);

bool Field_isHovered(Field field, Vector2 point);

void Field_SetRotation(Field field, float rotation);

void Field_Move(Field field, Vector2 delta);

void Field_MoveTo(Field field, Vector2 finalPoint, float duration);

void Field_SetScaleRatio(Field field, float scaleRatio);

void Field_SetScale(Field field, float scale, float duration);

void Field_MinimizeContent(Field field, float duration);

void Field_MedianizeContent(Field field, float duration);

void Field_MaximizeContent(Field field, float duration);

void Field_Update(Field field, float deltaTime);

void Field_UpdateLastPosition(Field field);

typedef Item (*getItemFuncMatrix) (Item item, int x, int y);

void Field_AssignMatrixObject(Field field, Item object, getItemFuncMatrix objSearchFunc, int sizeX, int sizeY);

void Field_SetTransparencyValue(Field field, float transparencyValue);

// Para MatrixObject
void Field_AssignSlotSprite(Field field, Texture2D txr);

Vector2 Field_GetPosition(Field field);

Vector2 Field_GetLastPosition(Field field);

float Field_GetRotation(Field field);

void Field_Draw(Field field);

/* ============================================ TURNOS / MAO / INIMIGO ============================================ */

/** Cor de destaque do campo (bordas e brilho); muda suavemente. Ex.: azul no turno do jogador, vermelho no do inimigo. */
void Field_SetAccent(Field field, Color accent);

/** Liga/desliga a interacao do jogador (arrastar e atacar). Desligar durante o turno do inimigo. */
void Field_SetInteractive(Field field, bool interactive);

/** Retorna true se ha' alguma carta animando, sendo arrastada/mirada ou com ataque pendente. */
bool Field_IsBusy(Field field);

/** Inicia a animacao de ataque de todas as cartas inimigas aptas a atacar (linha da frente do inimigo).
 *  Retorna true se alguma carta atacou. Depois de terminar (Field_IsBusy == false), chame oponenteAtaque(). */
bool Field_PlayEnemyAttackAnimations(Field field);

/** Chame Field_BeginLogicStep antes de uma funcao de logica que pode matar cartas (ex.: oponenteAtaque)
 *  e Field_EndLogicStep depois: as cartas que sumiram do campo sao liberadas. Retorna quantas morreram. */
void Field_BeginLogicStep(Field field);
int Field_EndLogicStep(Field field);

/** Coluna livre da linha do jogador sob o centro da carta (-1 se fora do campo ou ocupada). */
int Field_GetDropColumn(Field field, void* card);

/** Coloca uma carta (logica) no campo, na coluna col. A carta de interface nasce centrada em spawnCenter
 *  e desliza ate' o slot. Retorna false se a coluna estiver ocupada/invalida. */
bool Field_PlaceCard(Field field, void* carta, int col, Vector2 spawnCenter);

/** Destaca o slot onde a carta (de interface) seria jogada. */
void Field_DrawDropPreview(Field field, void* card);

void Field_DrawFromMatrixObject(Field field);

Lista Field_free(Field field);

#endif