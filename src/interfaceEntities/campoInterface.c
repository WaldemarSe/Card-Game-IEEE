#include "campoInterface.h"

#include <stdlib.h>
#include <stdio.h>

#include <math.h>
#include <raymath.h>

#include <animation.h>

#include "carta.h"
#include "campo.h"
#include "cartainterface.h"

typedef struct Slot{
    Rectangle rec;
    Color color;

    Item item;
} Slot;

typedef struct FieldStr {
    int id;

    Texture2D img;
    Animation anim;

    Rectangle rect;
    Vector2 lastPosition;

    float scaleRatio;

    bool hovered;

    float rotation;

    CurrentFieldScale scaleType;
    float time;

    Color cor;
    float transparencyValue;

    Lista content;
    int maxItems;

    Item matrix;
    getItemFuncMatrix matrixFunc;
    int matrixSizeX;
    int matrixSizeY;

    Slot** positionMatrix;

    // --- Interacao com as cartas (arrastar / atacar) ---
    Card dragged;           // Carta sendo arrastada (botao esquerdo)
    Vector2 grabOffset;     // Distancia entre o mouse e o canto da carta ao pegar

    Card aiming;            // Carta atacante sendo mirada (botao direito)

    Card atkCard;           // Atacante com animacao de ataque em andamento
    Card atkTarget;         // Alvo do ataque em andamento

    Color accent;           // Cor de destaque do campo (brilho/bordas), muda conforme o turno
    Color accentTarget;

    bool interactive;       // false: o jogador nao pode arrastar/atacar (turno do inimigo)

    Carta snapshot[64];     // Cartas presentes no campo antes de uma etapa de logica (ver Field_BeginLogicStep)
    int snapshotCount;
} FieldStr;

Field Field_Init(Rectangle rect, Texture2D txr, int maxItems){
    FieldStr* f = malloc(sizeof(FieldStr));
    if(f == NULL){
        printf("[ERROR]\n");
        printf("in campo.c: Field_Init()\n");
        printf("Failed to allocate field\n");
        return NULL;
    }

    static int id = 0;

    f->id = id;
    f->img = txr;

    f->anim = Animation_Init();
    Animation_AddPositionAnimation(f->anim, easeOutBack);
    Animation_AddScaleAnimation(f->anim, rect, easeOutBack);

    f->rect = rect;
    f->lastPosition = (Vector2){rect.x, rect.y};
    f->scaleRatio = 1.0f;

    f->hovered = false;

    f->rotation = 0.0f;

    f->cor = WHITE;
    f->transparencyValue = 1.0f;

    f->scaleType = MAXIMIZEDFIELD;
    f->time = 0.0f;

    f->content = criaLista();
    f->maxItems = maxItems;

    f->matrix = NULL;
    f->matrixFunc = NULL;
    f->matrixSizeX = 0.0f;
    f->matrixSizeY = 0.0f;

    f->positionMatrix = NULL;

    f->dragged = NULL;
    f->grabOffset = (Vector2){0, 0};
    f->aiming = NULL;
    f->atkCard = NULL;
    f->atkTarget = NULL;
    f->interactive = true;
    f->snapshotCount = 0;
    f->accent = (Color){80, 200, 255, 255};
    f->accentTarget = f->accent;

    id += 1;

    return f;
}

Rectangle Field_GetRect(Field field){
    return ((FieldStr*)field)->rect;
}

int Field_GetId(Field field){
    return ((FieldStr*)field)->id;
}

bool Field_isHovered(Field field, Vector2 point){
    FieldStr* f = (FieldStr*)field;

    f->hovered = CheckCollisionPointRec(point, f->rect);

    return f->hovered;
}

void Field_SetRotation(Field field, float rotation){
    ((FieldStr*)field)->rotation = rotation;
}

void Field_Move(Field field, Vector2 delta){
    FieldStr* f = (FieldStr*)field;

    f->rect.x += delta.x;
    f->rect.y += delta.y;
}

void Field_MoveTo(Field field, Vector2 finalPoint, float duration){
    FieldStr* f = (FieldStr*)field;

    Vector2 fPoint;
    fPoint.x = finalPoint.x - f->rect.width / 2;
    fPoint.y = finalPoint.y - f->rect.height / 2;

    Vector2 cPos = (Vector2){f->rect.x, f->rect.y};

    Animation_SetPosition(f->anim, cPos);
    Animation_MoveTo(f->anim, fPoint, duration);
}

void Field_SetScaleRatio(Field field, float scaleRatio){
    ((FieldStr*)field)->scaleRatio = scaleRatio;
}

void Field_SetScale(Field field, float scale, float duration){
    FieldStr* f = (FieldStr*)field;

    if(Animation_ScaleIsAnimating(f->anim)) Animation_EndResize(f->anim);
    f->rect = Animation_GetScale(f->anim);

    Animation_Resize(f->anim, scale, duration);
}

void Field_MinimizeContent(Field field, float duration){
    FieldStr* f = (FieldStr*)field;

    if(f->scaleType == MINIMIZEDFIELD) return;

    Field_SetScale(field, f->scaleRatio, duration);

    f->scaleType = MINIMIZEDFIELD;
}

void Field_MedianizeContent(Field field, float duration){
    FieldStr* f = (FieldStr*)field;

    if(f->scaleType == MEDIANIZEDFIELD) return;

    Field_SetScale(field, ((1.0f - f->scaleRatio) * 0.5f) + f->scaleRatio, duration);

    f->scaleType = MEDIANIZEDFIELD;
}

void Field_MaximizeContent(Field field, float duration){
    FieldStr* f = (FieldStr*)field;

    if(f->scaleType == MAXIMIZEDFIELD) return;

    Field_SetScale(field, 1.0f, duration);

    f->scaleType = MAXIMIZEDFIELD;
}

static void Field_UpdatePos(FieldStr* f, float deltaTime){
    Animation_UpdatePosition(f->anim, deltaTime);

    if(!Animation_PositionIsAnimating(f->anim)) return;

    Vector2 pos = Animation_GetPosition(f->anim);
    f->rect.x = pos.x;
    f->rect.y = pos.y;
}

static void Field_UpdateSize(FieldStr* f, float deltaTime){
    Animation_SetRectangle(f->anim, f->rect);
    Animation_UpdateScale(f->anim, deltaTime);

    if(!Animation_ScaleIsAnimating(f->anim)) return;

    f->rect = Animation_GetScale(f->anim);
}

/* ============================================ INTERACAO COM AS CARTAS ============================================ */
#define CARD_SETTLE_DURATION 0.35f  // Tempo da animacao de uma carta voltando/indo para seu slot
#define CARD_SNAP_DISTANCE   8.0f   // Abaixo disso a carta e' encaixada direto no slot

static Rectangle SlotRec(FieldStr* f, int i, int j){
    return f->positionMatrix[i][j].rec;
}

static Vector2 SlotCenter(FieldStr* f, int i, int j){
    Rectangle r = SlotRec(f, i, j);
    return (Vector2){r.x + r.width / 2.0f, r.y + r.height / 2.0f};
}

// Atualiza o item de cada slot de acordo com o estado atual do Campo (logica).
static void Field_SyncSlots(FieldStr* f){
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Carta carta = f->matrixFunc(f->matrix, i, j);
            f->positionMatrix[i][j].item = (carta != NULL) ? Card_GetById(getID(carta)) : NULL;
        }
    }
}

// Retorna a carta (logica) que corresponde 'a carta de interface.
static Carta CartaFromCard(FieldStr* f, Card card){
    if(card == NULL) return NULL;

    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Carta carta = f->matrixFunc(f->matrix, i, j);
            if(carta != NULL && getID(carta) == Card_GetId(card)) return carta;
        }
    }
    return NULL;
}

// Procura a carta sob o mouse que pertence ao jogador (playerFlag = true) ou ao oponente (false).
static Card PickCard(FieldStr* f, Vector2 mouse, bool playerFlag){
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Card card = f->positionMatrix[i][j].item;
            if(card == NULL) continue;

            Carta carta = f->matrixFunc(f->matrix, i, j);
            if(getPlayerFlag(carta) != playerFlag) continue;

            if(Card_isHovered(card, mouse)) return card;
        }
    }
    return NULL;
}

// Coluna da linha do jogador mais proxima ao centro da carta. -1 caso a carta esteja fora do campo.
static int NearestPlayerColumn(FieldStr* f, Card card){
    Rectangle r = Card_GetRect(card);
    Vector2 center = {r.x + r.width / 2.0f, r.y + r.height / 2.0f};

    if(!CheckCollisionPointRec(center, f->rect)) return -1;

    int row = f->matrixSizeX - 1;
    int best = -1;
    float bestDist = 0.0f;

    for(int j = 0; j < f->matrixSizeY; j++){
        float d = fabsf(center.x - SlotCenter(f, row, j).x);
        if(best == -1 || d < bestDist){
            best = j;
            bestDist = d;
        }
    }
    return best;
}

// Solta a carta arrastada: move (ou troca) na logica do campo. Se o destino for invalido, nada muda
// e a carta volta sozinha para o slot de origem (ver Field_SettleCards).
static void Field_DropCard(FieldStr* f, Card card){
    Carta carta = CartaFromCard(f, card);
    if(carta == NULL) return;

    int col = NearestPlayerColumn(f, card);
    if(col < 0) return;

    int row = f->matrixSizeX - 1;
    int oldCol = getPosY(carta);
    if(col == oldCol) return;

    Carta other = f->matrixFunc(f->matrix, row, col);

    removerCarta(f->matrix, carta);
    if(other != NULL){
        removerCarta(f->matrix, other);
        adicionarCarta(f->matrix, other, oldCol);
    }
    adicionarCarta(f->matrix, carta, col);

    Field_SyncSlots(f);
}

// Aplica o dano do ataque (mesmas regras de playerAtaque() em campo.c).
static void Field_ResolveAttack(FieldStr* f){
    Carta atacante = CartaFromCard(f, f->atkCard);
    Carta alvo = CartaFromCard(f, f->atkTarget);

    if(atacante != NULL && alvo != NULL){
        printf("[INFO]: Field_ResolveAttack() [campoInterface.c]\n");
        printf("Card [%d] is attacking Card [%d]\n", getID(atacante), getID(alvo));

        if(getAtk(atacante) >= getVida(alvo)){
            printf("Card [%d] killed!\n\n", getID(alvo));

            removerCarta(f->matrix, alvo);

            Texture2D txr = Card_free(f->atkTarget);
            UnloadTexture(txr);
            killCarta(alvo);
        }
        else{
            setVida(alvo, getVida(alvo) - getAtk(atacante));
            printf("Card [%d] injured! Remaining life: %d\n\n", getID(alvo), getVida(alvo));
        }
    }

    f->atkCard = NULL;
    f->atkTarget = NULL;

    Field_SyncSlots(f);
}

// Leva toda carta livre ate' o seu slot (apos soltar, trocar, mover ou atacar).
static void Field_SettleCards(FieldStr* f, float deltaTime){
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Card card = f->positionMatrix[i][j].item;
            if(card == NULL || card == f->dragged || Card_isOnAnimation(card)) continue;

            // A inclinacao (arrasto/animacao) volta a zero
            Card_SetRotation(card, Lerp(Card_GetRotation(card), 0.0f, 10.0f * deltaTime));

            Rectangle slot = SlotRec(f, i, j);
            Vector2 pos = Card_GetPosition(card);
            float dist = Vector2Distance(pos, (Vector2){slot.x, slot.y});

            if(dist < 0.5f) continue;

            if(dist < CARD_SNAP_DISTANCE) Card_SetRect(card, slot);
            else Card_MoveTo(card, SlotCenter(f, i, j), CARD_SETTLE_DURATION);
        }
    }
}

static void Field_UpdateCards(FieldStr* f, float deltaTime){
    Vector2 mouse = GetMousePosition();
    Vector2 mouseDelta = GetMouseDelta();

    Field_SyncSlots(f);

    // ---- Inicio das interacoes ----
    if(f->interactive && f->dragged == NULL && f->aiming == NULL){
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
            Card card = PickCard(f, mouse, true);
            if(card != NULL && !Card_isOnAnimation(card)){
                f->dragged = card;

                Vector2 pos = Card_GetPosition(card);
                f->grabOffset = (Vector2){mouse.x - pos.x, mouse.y - pos.y};
            }
        }
        else if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && f->atkCard == NULL){
            Card card = PickCard(f, mouse, true);
            if(card != NULL && !Card_isOnAnimation(card)) f->aiming = card;
        }
    }

    // ---- Arrastar (botao esquerdo) ----
    if(f->dragged != NULL){
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
            Vector2 wanted = {mouse.x - f->grabOffset.x, mouse.y - f->grabOffset.y};
            Card_Move(f->dragged, Vector2Subtract(wanted, Card_GetPosition(f->dragged)));

            float tilt = Clamp(mouseDelta.x * 1.2f, -25.5f, 25.5f);
            Card_SetRotation(f->dragged, Lerp(Card_GetRotation(f->dragged), tilt, 12.0f * deltaTime));
        }
        else{
            Field_DropCard(f, f->dragged);
            f->dragged = NULL;
        }
    }

    // ---- Atacar (botao direito + arrastar ate' o alvo) ----
    if(f->aiming != NULL && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)){
        Card target = PickCard(f, mouse, false);

        if(target != NULL){
            Card_Move(f->aiming, (Vector2){0, 0}); // Sincroniza o ponto inicial da animacao com a posicao atual
            Card_PlayAttackAnimation(f->aiming, Card_GetPosition(target));

            f->atkCard = f->aiming;
            f->atkTarget = target;
        }
        f->aiming = NULL;
    }

    // ---- Atualizacao das cartas ----
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Card card = f->positionMatrix[i][j].item;
            if(card != NULL) Card_Update(card, deltaTime);
        }
    }

    // O dano e' aplicado quando a animacao de ataque termina
    if(f->atkCard != NULL && !Card_isOnAnimation(f->atkCard)) Field_ResolveAttack(f);

    Field_SettleCards(f, deltaTime);
}

void Field_SetInteractive(Field field, bool interactive){
    FieldStr* f = (FieldStr*)field;
    f->interactive = interactive;

    // Cancela interacoes em andamento
    if(!interactive){
        f->dragged = NULL;
        f->aiming = NULL;
    }
}

bool Field_IsBusy(Field field){
    FieldStr* f = (FieldStr*)field;
    if(f->dragged != NULL || f->aiming != NULL || f->atkCard != NULL) return true;

    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Card card = f->positionMatrix[i][j].item;
            if(card != NULL && Card_isOnAnimation(card)) return true;
        }
    }
    return false;
}

bool Field_PlayEnemyAttackAnimations(Field field){
    FieldStr* f = (FieldStr*)field;

    // Mesma regra de oponenteAtaque(): cartas inimigas da linha ROWS-2 atacam a carta 'a frente (linha ROWS-1)
    int attackRow = f->matrixSizeX - 2;
    int playerRow = f->matrixSizeX - 1;
    bool any = false;

    Field_SyncSlots(f);

    for(int j = 0; j < f->matrixSizeY; j++){
        Card attacker = f->positionMatrix[attackRow][j].item;
        if(attacker == NULL || Card_isOnAnimation(attacker)) continue;

        // Sem carta 'a frente o ataque vai direto no jogador: a carta avanca ate' o slot vazio
        Rectangle target = SlotRec(f, playerRow, j);
        Card front = f->positionMatrix[playerRow][j].item;
        if(front != NULL) target = Card_GetRect(front);

        Card_Move(attacker, (Vector2){0, 0});
        Card_PlayAttackAnimation(attacker, (Vector2){target.x, target.y});
        any = true;
    }
    return any;
}

void Field_BeginLogicStep(Field field){
    FieldStr* f = (FieldStr*)field;

    f->snapshotCount = 0;
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Carta carta = f->matrixFunc(f->matrix, i, j);
            if(carta != NULL && f->snapshotCount < 64) f->snapshot[f->snapshotCount++] = carta;
        }
    }
}

int Field_EndLogicStep(Field field){
    FieldStr* f = (FieldStr*)field;
    int removed = 0;

    for(int k = 0; k < f->snapshotCount; k++){
        Carta carta = f->snapshot[k];
        bool stillThere = false;

        for(int i = 0; i < f->matrixSizeX && !stillThere; i++){
            for(int j = 0; j < f->matrixSizeY; j++){
                if(f->matrixFunc(f->matrix, i, j) == carta){
                    stillThere = true;
                    break;
                }
            }
        }

        if(!stillThere){
            Card card = Card_GetById(getID(carta));
            if(card != NULL){
                Texture2D txr = Card_free(card);
                UnloadTexture(txr);
            }
            killCarta(carta);
            removed++;
        }
    }

    f->snapshotCount = 0;
    Field_SyncSlots(f);
    return removed;
}

int Field_GetDropColumn(Field field, Card card){
    FieldStr* f = (FieldStr*)field;
    int col = NearestPlayerColumn(f, card);
    if(col < 0) return -1;

    // Slot ocupado nao serve para jogar uma carta da mao
    if(f->matrixFunc(f->matrix, f->matrixSizeX - 1, col) != NULL) return -1;
    return col;
}

bool Field_PlaceCard(Field field, Carta carta, int col, Vector2 spawnCenter){
    FieldStr* f = (FieldStr*)field;
    if(carta == NULL) return false;

    // Linha do dono: jogador embaixo, inimigo em cima (mesma regra de adicionarCarta())
    int row = getPlayerFlag(carta) ? f->matrixSizeX - 1 : 0;
    if(col < 0 || col >= f->matrixSizeY || f->matrixFunc(f->matrix, row, col) != NULL) return false;

    if(!adicionarCarta(f->matrix, carta, col)) return false;

    // A carta nasce no tamanho do slot, centrada em spawnCenter, e desliza ate' ele (Field_SettleCards)
    Card card = Card_GetById(getID(carta));
    Rectangle slot = SlotRec(f, row, col);
    if(card != NULL){
        Card_SetRotation(card, 0.0f);
        Card_SetRect(card, (Rectangle){spawnCenter.x - slot.width / 2.0f, spawnCenter.y - slot.height / 2.0f, slot.width, slot.height});
    }

    Field_SyncSlots(f);
    return true;
}

void Field_DrawDropPreview(Field field, Card card){
    FieldStr* f = (FieldStr*)field;
    int col = Field_GetDropColumn(field, card);
    if(col >= 0) DrawRectangleLinesEx(SlotRec(f, f->matrixSizeX - 1, col), 2.0f, Fade(GREEN, f->transparencyValue));
}
/* ================================================================================================================= */

void Field_Update(Field field, float deltaTime){
    FieldStr* f = (FieldStr*)field;

    Field_UpdatePos(f, deltaTime);
    Field_UpdateSize(f, deltaTime);

    f->accent = ColorLerp(f->accent, f->accentTarget, fminf(1.0f, 6.0f * deltaTime));

    if(f->positionMatrix != NULL) Field_UpdateCards(f, deltaTime);
}

void Field_SetAccent(Field field, Color accent){
    ((FieldStr*)field)->accentTarget = accent;
}

void Field_UpdateLastPosition(Field field){
    FieldStr* f = (FieldStr*)field;

    f->lastPosition = (Vector2){f->rect.x, f->rect.y};
}

void Field_AssignMatrixObject(Field field, Item object, getItemFuncMatrix objSearchFunc, int sizeX, int sizeY){
    FieldStr* f = (FieldStr*)field;

    f->matrix = object;
    f->matrixFunc = objSearchFunc;
    f->matrixSizeX = sizeX;
    f->matrixSizeY = sizeY;

    f->positionMatrix = (Slot**)malloc(sizeof(Slot*) * f->matrixSizeX);

    Vector2 step = {f->rect.width / (f->matrixSizeY + 1), f->rect.height / (f->matrixSizeX + 1)};

    for(int i = 0; i < f->matrixSizeX; i++){
        f->positionMatrix[i] = (Slot*)malloc(sizeof(Slot) * f->matrixSizeY);
        for(int j = 0; j < f->matrixSizeY; j++){
            Vector2 widthHeight = {step.y * 3.0f / 4.8f, step.y / 1.2f};
            Vector2 xyaxis = {f->rect.x + step.x + (j * step.x) - widthHeight.x / 2.0f, f->rect.y + step.y + (i * step.y) - widthHeight.y / 2.0f};

            f->positionMatrix[i][j].rec = (Rectangle){xyaxis.x, xyaxis.y, widthHeight.x, widthHeight.y};
            f->positionMatrix[i][j].color = ColorLerp(WHITE, (Color){0}, 0.4f);

            Carta carta = objSearchFunc(object, i, j);
            int id = -1;
            
            Card card = NULL;

            if(carta != NULL){
                id = getID(carta);
                card = Card_GetById(id);

                Card_SetRect(card, (Rectangle){xyaxis.x, xyaxis.y, widthHeight.x, widthHeight.y});
            }

            f->positionMatrix[i][j].item = card;
        }
    }
}

void Field_SetTransparencyValue(Field field, float transparencyValue){
    FieldStr* f = (FieldStr*)field;
    f->transparencyValue = transparencyValue;
}

Vector2 Field_GetPosition(Field field){
    FieldStr* f = (FieldStr*)field;
    return (Vector2){f->rect.x, f->rect.y};
}

Vector2 Field_GetLastPosition(Field field){
    return ((FieldStr*)field)->lastPosition;
}

float Field_GetRotation(Field field){
    return ((FieldStr*)field)->rotation;
}

// Desenha a carta e seus atributos (ataque 'a esquerda, vida 'a direita).
static void DrawCardWithStats(FieldStr* f, int i, int j){
    Card card = f->positionMatrix[i][j].item;
    Carta carta = f->matrixFunc(f->matrix, i, j);

    Card_Draw(card);

    if(carta == NULL) return;

    Rectangle r = Card_GetRect(card);
    const char* hp = TextFormat("%d", getVida(carta));

    DrawText(TextFormat("%d", getAtk(carta)), (int)r.x + 2, (int)(r.y + r.height) + 1, 10, ORANGE);
    DrawText(hp, (int)(r.x + r.width) - MeasureText(hp, 10) - 2, (int)(r.y + r.height) + 1, 10, GREEN);
}

/* ================================================== VISUAL ================================================== */
static void DrawCornerBrackets(Rectangle r, float len, float thick, Color c){
    // Cada canto recebe um "L"
    DrawRectangle((int)r.x - 2, (int)r.y - 2, (int)len, (int)thick, c);
    DrawRectangle((int)r.x - 2, (int)r.y - 2, (int)thick, (int)len, c);

    DrawRectangle((int)(r.x + r.width - len) + 2, (int)r.y - 2, (int)len, (int)thick, c);
    DrawRectangle((int)(r.x + r.width - thick) + 2, (int)r.y - 2, (int)thick, (int)len, c);

    DrawRectangle((int)r.x - 2, (int)(r.y + r.height - thick) + 2, (int)len, (int)thick, c);
    DrawRectangle((int)r.x - 2, (int)(r.y + r.height - len) + 2, (int)thick, (int)len, c);

    DrawRectangle((int)(r.x + r.width - len) + 2, (int)(r.y + r.height - thick) + 2, (int)len, (int)thick, c);
    DrawRectangle((int)(r.x + r.width - thick) + 2, (int)(r.y + r.height - len) + 2, (int)thick, (int)len, c);
}

static void DrawSlot(FieldStr* f, Slot s, bool playerRow){
    Color base = playerRow ? (Color){70, 150, 255, 255} : (Color){255, 80, 90, 255};

    DrawRectangleRec(s.rec, Fade(BLACK, 0.4f));
    DrawRectangleLinesEx(s.rec, 1.5f, Fade(base, f->transparencyValue * 0.35f));

    // Cantos marcados do slot
    float t = 6.0f;
    Color c = Fade(f->accent, f->transparencyValue * 0.8f);
    DrawRectangle((int)s.rec.x - 1, (int)s.rec.y - 1, (int)t, 2, c);
    DrawRectangle((int)s.rec.x - 1, (int)s.rec.y - 1, 2, (int)t, c);
    DrawRectangle((int)(s.rec.x + s.rec.width - t) + 1, (int)s.rec.y - 1, (int)t, 2, c);
    DrawRectangle((int)(s.rec.x + s.rec.width) - 1, (int)s.rec.y - 1, 2, (int)t, c);
    DrawRectangle((int)s.rec.x - 1, (int)(s.rec.y + s.rec.height) - 1, (int)t, 2, c);
    DrawRectangle((int)s.rec.x - 1, (int)(s.rec.y + s.rec.height - t) + 1, 2, (int)t, c);
    DrawRectangle((int)(s.rec.x + s.rec.width - t) + 1, (int)(s.rec.y + s.rec.height) - 1, (int)t, 2, c);
    DrawRectangle((int)(s.rec.x + s.rec.width) - 1, (int)(s.rec.y + s.rec.height - t) + 1, 2, (int)t, c);
}
/* ============================================================================================================ */

static void DrawSlotsFromPositionMatrix(FieldStr* f){
    // Slots
    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            DrawSlot(f, f->positionMatrix[i][j], i == f->matrixSizeX - 1);
        }
    }

    // Destaque do slot onde a carta arrastada sera' solta
    if(f->dragged != NULL){
        int col = NearestPlayerColumn(f, f->dragged);
        if(col >= 0) DrawRectangleLinesEx(SlotRec(f, f->matrixSizeX - 1, col), 2.0f, Fade(GREEN, f->transparencyValue));
    }

    // Cartas paradas, depois as que estao animando e por ultimo a arrastada (fica por cima)
    for(int pass = 0; pass < 3; pass++){
        for(int i = 0; i < f->matrixSizeX; i++){
            for(int j = 0; j < f->matrixSizeY; j++){
                Card card = f->positionMatrix[i][j].item;
                if(card == NULL) continue;

                int layer = (card == f->dragged) ? 2 : (Card_isOnAnimation(card) ? 1 : 0);
                if(layer == pass) DrawCardWithStats(f, i, j);
            }
        }
    }

    // Seta de ataque (botao direito) e destaque do alvo
    if(f->aiming != NULL){
        Vector2 mouse = GetMousePosition();
        Rectangle r = Card_GetRect(f->aiming);
        Vector2 start = {r.x + r.width / 2.0f, r.y + r.height / 2.0f};

        Card target = PickCard(f, mouse, false);
        if(target != NULL) DrawRectangleLinesEx(increaseRecSizeEvenly(Card_GetRect(target), 1.1f), 2.0f, RED);

        DrawArrow(start, mouse, 15.0f, 8.0f, 0.0f, RED);
    }
}

void Field_Draw(Field field){
    FieldStr* f = (FieldStr*)field;

    // Sem matriz associada so' desenha o contorno do campo
    if(f->positionMatrix == NULL){
        DrawRectangleLinesEx(f->rect, 2.0f, Fade(f->cor, f->transparencyValue));
        return;
    }

    if(f->img.id == 0){
        DrawCornerBrackets(f->rect, 10.0f, 3.0f, Fade(f->cor, f->transparencyValue));
        DrawSlotsFromPositionMatrix(f);
        return;
    }

    Rectangle source = (Rectangle){0, 0, (float)f->img.width, (float)f->img.height};
    Rectangle dest = (Rectangle){
        f->rect.x + f->rect.width / 2.0f,
        f->rect.y + f->rect.height / 2.0f,
        f->rect.width,
        f->rect.height
    };
    Vector2 origin = (Vector2){f->rect.width / 2.0f, f->rect.height / 2.0f};

    DrawTexturePro(f->img, source, dest, origin, f->rotation, f->cor);
    DrawSlotsFromPositionMatrix(f);
}

void Field_DrawFromMatrixObject(Field field){
    FieldStr* f = (FieldStr*)field;

    // Textura e' opcional: sem ela, desenha so' o contorno do campo
    if(f->img.id == 0){
        DrawRectangleLinesEx(f->rect, 2.0f, f->cor);
    }
    else{
        Rectangle source = (Rectangle){0, 0, (float)f->img.width, (float)f->img.height};
        Rectangle dest = (Rectangle){
            f->rect.x + f->rect.width / 2.0f,
            f->rect.y + f->rect.height / 2.0f,
            f->rect.width,
            f->rect.height
        };
        Vector2 origin = (Vector2){f->rect.width / 2.0f, f->rect.height / 2.0f};

        DrawTexturePro(f->img, source, dest, origin, f->rotation, f->cor);
    }
    // ---

    for(int i = 0; i < f->matrixSizeX; i++){
        for(int j = 0; j < f->matrixSizeY; j++){
            Carta c = f->matrixFunc(f->matrix, i, j);

            if(c != NULL){
                int id = getID(c);

                Card card = Card_GetById(id);
                Card_Draw(card);
                printf("\n Drawing card number: %d", Card_GetId(card));
            }
        }
    }
}

static void FreePositionMatrix(FieldStr* f){
    for(int i = 0; i < f->matrixSizeX; i++){
        free(f->positionMatrix[i]);
    }
    free(f->positionMatrix);
}

Lista Field_free(Field field){
    FieldStr* f = (FieldStr*)field;

    Lista content = f->content;
    f->content = NULL;
    
    FreePositionMatrix(f);

    Animation_Free(f->anim);
    free(f);

    return content;
}