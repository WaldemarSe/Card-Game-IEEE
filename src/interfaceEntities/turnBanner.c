#include "turnBanner.h"

#include <stdlib.h>
#include <math.h>

#include <raymath.h>

#include <animation.h>
#include <textObject.h>
#include <delimiters.h>
#include <utils.h>

#define BANNER_FONT_SIZE 64
#define BANNER_SPACING 4.0f
#define BAND_HEIGHT 120.0f

#define TIME_BAND_OPEN 0.30f
#define TIME_SLIDE_IN 0.55f
#define TIME_HOLD 0.80f
#define TIME_SLIDE_OUT 0.45f
#define TIME_BAND_CLOSE 0.25f

typedef enum {
    PHASE_IDLE = 0,
    PHASE_IN,       // Faixa abre e o texto entra
    PHASE_HOLD,     // Texto parado (so' a onda das letras)
    PHASE_OUT,      // Texto sai
    PHASE_CLOSE     // Faixa fecha
} BannerPhase;

typedef struct BannerStr {
    Font* font;

    TextObject text;
    TextObject shadow;

    Animation slide;    // position.x = posicao X do texto
    Animation band;     // position.x = altura atual da faixa

    BannerPhase phase;
    float timer;

    float textWidth;
    Color accent;
} BannerStr;

static float ZeroFunc(float t){
    (void)t;
    return 0.0f;
}

// Onda vertical por letra (o TextObject soma o progresso da animacao + indice * delta)
static float WaveFunc(float t){
    return sinf(2.0f * PI * t) * 7.0f;
}

static TextObject MakeText(Font* font){
    TextObject t = Text_Init("");
    Text_SetFontSize(t, BANNER_FONT_SIZE);
    Text_SetSpacing(t, BANNER_SPACING);
    Text_AddAnimation(t, ZeroFunc, 0.0f, WaveFunc, 0.12f);
    if(font != NULL) Text_AssignTrueTypeFont(t, font);
    return t;
}

TurnBanner Banner_Init(Font* font){
    BannerStr* b = (BannerStr*)malloc(sizeof(BannerStr));
    if(b == NULL) return NULL;

    b->font = font;
    b->text = MakeText(font);
    b->shadow = MakeText(font);

    b->slide = Animation_Init();
    Animation_AddPositionAnimation(b->slide, easeOutBack);

    b->band = Animation_Init();
    Animation_AddPositionAnimation(b->band, easeOutFunction);
    Animation_SetPosition(b->band, (Vector2){0, 0});

    b->phase = PHASE_IDLE;
    b->timer = 0.0f;
    b->textWidth = 0.0f;
    b->accent = WHITE;

    return b;
}

void Banner_Show(TurnBanner banner, const char* text, Color accent){
    BannerStr* b = (BannerStr*)banner;

    Text_Set(b->text, text);
    Text_Set(b->shadow, text);
    Text_SetColor(b->text, WHITE);
    Text_SetColor(b->shadow, (Color){0, 0, 0, 170});

    Font font = (b->font != NULL) ? *b->font : GetFontDefault();
    b->textWidth = MeasureTextEx(font, text, BANNER_FONT_SIZE, BANNER_SPACING).x;
    b->accent = accent;

    // Texto: entra pela esquerda ate' o centro (easeOutBack passa um pouco e volta)
    Animation_SetPositionFunction(b->slide, easeOutBack);
    Animation_SetPosition(b->slide, (Vector2){-b->textWidth - 40.0f, 0});
    Animation_MoveTo(b->slide, (Vector2){SCREEN_WIDTH / 2.0f - b->textWidth / 2.0f, 0}, TIME_SLIDE_IN);

    // Faixa: abre de altura 0 ate' BAND_HEIGHT
    Animation_SetPositionFunction(b->band, easeOutFunction);
    Animation_SetPosition(b->band, (Vector2){0, 0});
    Animation_MoveTo(b->band, (Vector2){BAND_HEIGHT, 0}, TIME_BAND_OPEN);

    b->phase = PHASE_IN;
    b->timer = 0.0f;
}

bool Banner_IsPlaying(TurnBanner banner){
    return ((BannerStr*)banner)->phase != PHASE_IDLE;
}

void Banner_Update(TurnBanner banner, float deltaTime){
    BannerStr* b = (BannerStr*)banner;
    if(b->phase == PHASE_IDLE) return;

    Animation_UpdatePosition(b->slide, deltaTime);
    Animation_UpdatePosition(b->band, deltaTime);
    b->timer += deltaTime;

    switch(b->phase){
        case PHASE_IN:
            if(!Animation_PositionIsAnimating(b->slide) && !Animation_PositionIsAnimating(b->band)){
                b->phase = PHASE_HOLD;
                b->timer = 0.0f;
            }
            break;

        case PHASE_HOLD:
            if(b->timer >= TIME_HOLD){
                // Texto sai pela direita acelerando
                Vector2 now = Animation_GetPosition(b->slide);
                Animation_SetPositionFunction(b->slide, easeInFunction);
                Animation_SetPosition(b->slide, now);
                Animation_MoveTo(b->slide, (Vector2){SCREEN_WIDTH + 40.0f, 0}, TIME_SLIDE_OUT);

                b->phase = PHASE_OUT;
                b->timer = 0.0f;
            }
            break;

        case PHASE_OUT:
            if(!Animation_PositionIsAnimating(b->slide)){
                // Faixa fecha
                Animation_SetPositionFunction(b->band, easeInFunction);
                Animation_SetPosition(b->band, (Vector2){BAND_HEIGHT, 0});
                Animation_MoveTo(b->band, (Vector2){0, 0}, TIME_BAND_CLOSE);

                b->phase = PHASE_CLOSE;
                b->timer = 0.0f;
            }
            break;

        case PHASE_CLOSE:
            if(!Animation_PositionIsAnimating(b->band)){
                b->phase = PHASE_IDLE;
                b->timer = 0.0f;
            }
            break;

        case PHASE_IDLE:
            break;
    }
}

void Banner_Draw(TurnBanner banner, float deltaTime){
    BannerStr* b = (BannerStr*)banner;
    if(b->phase == PHASE_IDLE) return;

    float h = fmaxf(0.0f, Animation_GetPosition(b->band).x);
    float y = SCREEN_HEIGHT / 2.0f - h / 2.0f;

    // Faixa escura com linhas de destaque
    DrawRectangle(0, (int)y, SCREEN_WIDTH, (int)h, Fade(BLACK, 0.78f));
    DrawRectangleGradientV(0, (int)y, SCREEN_WIDTH, (int)(h / 2.0f), Fade(b->accent, 0.18f), Fade(b->accent, 0.0f));
    DrawRectangle(0, (int)y - 2, SCREEN_WIDTH, 4, Fade(b->accent, 0.35f));
    DrawRectangle(0, (int)(y + h) - 2, SCREEN_WIDTH, 4, Fade(b->accent, 0.35f));

    if(h > BAND_HEIGHT * 0.6f){
        float x = Animation_GetPosition(b->slide).x;
        float ty = SCREEN_HEIGHT / 2.0f - BANNER_FONT_SIZE / 2.0f - 4.0f;

        Text_SetPosition(b->shadow, (Vector2){x + 4.0f, ty + 4.0f});
        Text_DrawAnimated(b->shadow, deltaTime);

        Text_SetColor(b->text, WHITE);
        Text_SetPosition(b->text, (Vector2){x, ty});
        Text_DrawAnimated(b->text, deltaTime);
    }
}

void Banner_Free(TurnBanner banner){
    BannerStr* b = (BannerStr*)banner;
    if(b == NULL) return;

    Text_Free(b->text);
    Text_Free(b->shadow);
    Animation_Free(b->slide);
    Animation_Free(b->band);
    free(b);
}
