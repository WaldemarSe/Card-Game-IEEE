#include "maoInterface.h"

#include <stdlib.h>
#include <math.h>

#include <raymath.h>

#include <delimiters.h>

#include "carta.h"
#include "campo.h"
#include "cartainterface.h"

#define HAND_MAX_KNOWN 32

#define CARD_W 66.0f
#define CARD_H 88.0f
#define HOVER_SCALE 1.4f
#define HOVER_LIFT 45.0f
#define FAN_ANGLE_STEP 6.0f     // graus entre cartas vizinhas
#define FAN_SPACING 62.0f       // distancia horizontal maxima entre cartas
#define FAN_MAX_WIDTH 420.0f
#define FAN_ARC 4.0f            // quanto as cartas das pontas descem

typedef struct HandStr {
    Rectangle area;
    Lista mao;
    Field field;

    bool interactive;

    Card hovered;
    Card dragged;
    Vector2 grabOffset;

    int known[HAND_MAX_KNOWN];  // ids de cartas que ja' foram posicionadas no leque
    int knownCount;
} HandStr;

static bool sameItem(Item a, Item b){
    return a == b;
}

Hand Hand_Init(Rectangle area, Lista mao, Field field){
    HandStr* h = (HandStr*)malloc(sizeof(HandStr));
    if(h == NULL) return NULL;

    h->area = area;
    h->mao = mao;
    h->field = field;
    h->interactive = true;
    h->hovered = NULL;
    h->dragged = NULL;
    h->grabOffset = (Vector2){0, 0};
    h->knownCount = 0;

    return h;
}

void Hand_SetInteractive(Hand hand, bool interactive){
    HandStr* h = (HandStr*)hand;
    h->interactive = interactive;
    if(!interactive) h->dragged = NULL;
}

static bool IsKnown(HandStr* h, int id){
    for(int i = 0; i < h->knownCount; i++) if(h->known[i] == id) return true;
    return false;
}

// Posicao-alvo (centro), tamanho e rotacao da carta de indice idx no leque.
static void FanTarget(HandStr* h, int idx, int count, bool hovered, Rectangle* rect, float* rotation){
    float t = idx - (count - 1) / 2.0f;

    float spacing = FAN_SPACING;
    if(count > 1 && spacing * (count - 1) > FAN_MAX_WIDTH) spacing = FAN_MAX_WIDTH / (count - 1);

    float cx = h->area.x + h->area.width / 2.0f + t * spacing;
    float cy = h->area.y + h->area.height - CARD_H / 2.0f - 6.0f + t * t * FAN_ARC;
    float w = CARD_W, hgt = CARD_H;
    float rot = t * FAN_ANGLE_STEP;

    if(hovered){
        w *= HOVER_SCALE;
        hgt *= HOVER_SCALE;
        cy -= HOVER_LIFT;
        rot = 0.0f;
    }

    *rect = (Rectangle){cx - w / 2.0f, cy - hgt / 2.0f, w, hgt};
    *rotation = rot;
}

static Rectangle LerpRect(Rectangle a, Rectangle b, float t){
    return (Rectangle){Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.width, b.width, t), Lerp(a.height, b.height, t)};
}

static Card HandCard(HandStr* h, int idx){
    Carta carta = getItemLista(h->mao, idx);
    return carta == NULL ? NULL : Card_GetById(getID(carta));
}

static void PlayDragged(HandStr* h){
    Card card = h->dragged;
    h->dragged = NULL;

    int col = Field_GetDropColumn(h->field, card);
    if(col < 0) return; // volta para o leque sozinha

    int n = listaTamanho(h->mao);
    for(int i = 0; i < n; i++){
        Carta carta = getItemLista(h->mao, i);
        if(carta == NULL || Card_GetId(card) != getID(carta)) continue;

        Rectangle r = Card_GetRect(card);
        Vector2 center = {r.x + r.width / 2.0f, r.y + r.height / 2.0f};

        remover(h->mao, sameItem, carta);
        if(!Field_PlaceCard(h->field, carta, col, center)) inserirInicio(h->mao, carta); // seguranca
        return;
    }
}

void Hand_Update(Hand hand, float deltaTime){
    HandStr* h = (HandStr*)hand;

    Vector2 mouse = GetMousePosition();
    int n = listaTamanho(h->mao);
    float k = fminf(1.0f, 14.0f * deltaTime);

    // Cartas novas na mao nascem fora da tela (canto inferior direito) e voam ate' o leque
    for(int i = 0; i < n; i++){
        Card card = HandCard(h, i);
        if(card == NULL) continue;

        int id = Card_GetId(card);
        if(!IsKnown(h, id) && h->knownCount < HAND_MAX_KNOWN){
            h->known[h->knownCount++] = id;
            Card_SetRect(card, (Rectangle){SCREEN_WIDTH + 100, SCREEN_HEIGHT + 100, CARD_W, CARD_H});
        }
    }

    // Hover (mantem a carta atual enquanto o mouse estiver sobre ela, para nao piscar entre vizinhas)
    if(h->dragged == NULL){
        Card keep = h->hovered;
        h->hovered = NULL;

        if(h->interactive){
            if(keep != NULL && CheckCollisionPointRec(mouse, Card_GetRect(keep)) && Card_GetId(keep) >= 0){
                // Confere se a carta ainda esta na mao
                for(int i = 0; i < n; i++) if(HandCard(h, i) == keep) h->hovered = keep;
            }
            if(h->hovered == NULL){
                for(int i = n - 1; i >= 0; i--){
                    Card card = HandCard(h, i);
                    if(card != NULL && CheckCollisionPointRec(mouse, Card_GetRect(card))){
                        h->hovered = card;
                        break;
                    }
                }
            }
        }
    }

    // Arrastar para o campo (botao esquerdo)
    if(h->interactive && h->dragged == NULL && h->hovered != NULL && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
        h->dragged = h->hovered;

        Rectangle r = Card_GetRect(h->dragged);
        h->grabOffset = (Vector2){mouse.x - (r.x + r.width / 2.0f), mouse.y - (r.y + r.height / 2.0f)};
    }

    if(h->dragged != NULL){
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
            // A carta encolhe para o tamanho do slot e segue o mouse
            Rectangle r = Card_GetRect(h->dragged);
            float w = Lerp(r.width, CARD_W, k), hgt = Lerp(r.height, CARD_H, k);
            float cx = mouse.x - h->grabOffset.x, cy = mouse.y - h->grabOffset.y;

            Card_SetRect(h->dragged, (Rectangle){cx - w / 2.0f, cy - hgt / 2.0f, w, hgt});

            float tilt = Clamp(GetMouseDelta().x * 1.2f, -25.5f, 25.5f);
            Card_SetRotation(h->dragged, Lerp(Card_GetRotation(h->dragged), tilt, k));
        }
        else PlayDragged(h);
    }

    // Anima o leque
    n = listaTamanho(h->mao);
    for(int i = 0; i < n; i++){
        Card card = HandCard(h, i);
        if(card == NULL || card == h->dragged) continue;

        Rectangle target;
        float rot;
        FanTarget(h, i, n, card == h->hovered, &target, &rot);

        Card_SetRect(card, LerpRect(Card_GetRect(card), target, k));
        Card_SetRotation(card, Lerp(Card_GetRotation(card), rot, k));
    }
}

static void DrawHandCard(Card card, Carta carta){
    Card_Draw(card);

    Rectangle r = Card_GetRect(card);
    int fs = (int)(r.height / 8.0f);
    const char* hp = TextFormat("%d", getVida(carta));

    DrawText(TextFormat("%d", getAtk(carta)), (int)r.x + 3, (int)(r.y + r.height) - fs - 2, fs, ORANGE);
    DrawText(hp, (int)(r.x + r.width) - MeasureText(hp, fs) - 3, (int)(r.y + r.height) - fs - 2, fs, GREEN);
}

void Hand_Draw(Hand hand){
    HandStr* h = (HandStr*)hand;
    int n = listaTamanho(h->mao);
    
    if(h->dragged != NULL) Field_DrawDropPreview(h->field, h->dragged);
    
    // Esquerda -> direita (a da direita fica por cima), depois a destacada e por fim a arrastada
    for(int pass = 0; pass < 3; pass++){
        for(int i = 0; i < n; i++){
            Carta carta = getItemLista(h->mao, i);
            Card card = HandCard(h, i);
            if(card == NULL) continue;

            int layer = (card == h->dragged) ? 2 : (card == h->hovered ? 1 : 0);
            if(layer == pass) DrawHandCard(card, carta);
        }
    }

}

void Hand_Free(Hand hand){
    free(hand);
}
