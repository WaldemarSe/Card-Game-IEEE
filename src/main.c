#include <stdio.h>
#include <stdlib.h>
#include <direct.h>
#include <time.h>

#include <raylib.h>
#include <raymath.h>

#include <imageObject.h>
#include <textObject.h>
#include <button.h>

#include <delimiters.h>
#include <utils.h>

#include "screen.h"

#include "carta.h"
#include "campo.h"

extern Screen TestScreen, MenuScreen, GameScreen;
Screen gScreens[3];

static ScreenId current, next;
static bool changeScreen = false;

typedef enum TransitionState{
    TRANSITION_OFF,
    TRANSITION_BEGINING,
    TRANSITION_LOADING,
    TRANSITION_ENDING,
} TransitionState;

static TransitionState transitionState = TRANSITION_OFF;

static Animation transtionAnimFunc = NULL;
static Rectangle transitionRec = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
static bool triggerIn = true;
static bool triggerOut = true;

void drawTransition(){
    DrawRectangleRec(transitionRec, BLACK);
}

bool screenExecTransition(float deltaTime){
    if(triggerIn){
        Animation_MoveTo(transtionAnimFunc, Vector2Zero(), 0.5f);
        triggerIn = false;
    }

    Animation_UpdatePosition(transtionAnimFunc, deltaTime);
    transitionRec.x = Animation_GetPosition(transtionAnimFunc).x;

    bool ended = !Animation_PositionIsAnimating(transtionAnimFunc);

    if(ended) Animation_SetPosition(transtionAnimFunc, Vector2Zero());
    return ended;
}

bool screenEndTransition(float deltaTime){
    if(triggerOut){
        Animation_MoveTo(transtionAnimFunc, (Vector2){SCREEN_WIDTH, 0}, 0.5f);
        triggerOut = false;
    }

    Animation_UpdatePosition(transtionAnimFunc, deltaTime);
    transitionRec.x = Animation_GetPosition(transtionAnimFunc).x;

    return !Animation_PositionIsAnimating(transtionAnimFunc);
}

static void resetTransition(){
    triggerIn = true;
    triggerOut = true;
    transitionRec.x = -SCREEN_WIDTH;
    Animation_SetPosition(transtionAnimFunc, (Vector2){-SCREEN_WIDTH, 0});
}

void ChangeScreen(ScreenId id){
    if(transitionState != TRANSITION_OFF) return;
    next = id;
    transitionState = TRANSITION_BEGINING;
}

int main(){
    printf("\n\n\n");
    printf("|| ========================== Starting Raylib ========================== ||\n\n");
    // Inicializa a tela
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "CardGame - IEEE");
    SetTargetFPS(60);
    srand(time(NULL));

    // Pega o caminho da aplicação (para usar nos paths futuros)
    _chdir(GetApplicationDirectory());
    
    Game game = Game_Load(); // (recursos, so' a fonte por enquanto)

    gScreens[0] = TestScreen;
    gScreens[1] = MenuScreen;
    gScreens[2] = GameScreen;
    // gScreens[...] == ... (caso tenham mais telas)

    current = MENUSCREEN;
    gScreens[current].Init(game);

    transtionAnimFunc = Animation_Init();
    Animation_AddPositionAnimation(transtionAnimFunc, easeInOutCubic);
    Animation_SetPosition(transtionAnimFunc, (Vector2){-SCREEN_WIDTH, 0});

    bool screenLoaded = true;

    // Tela
    while(!WindowShouldClose()){
        float deltaTime = GetFrameTime();
        if(deltaTime > 1.0f/30.0f) deltaTime = 1.0f/30.0f;

        // Transição de tela
        switch(transitionState){
            case TRANSITION_OFF:
                gScreens[current].Update(game, deltaTime);
                break;

            case TRANSITION_BEGINING:
                gScreens[current].Update(game, deltaTime);
                if(screenExecTransition(deltaTime)){
                    transitionState = TRANSITION_LOADING;
                }
                break;

            case TRANSITION_LOADING:
                screenLoaded = false;

                gScreens[current].Unload(game);
                current = next;
                gScreens[current].Init(game);

                screenLoaded = true;

                transitionState = TRANSITION_ENDING;
                break;

            case TRANSITION_ENDING:
                gScreens[current].Update(game, deltaTime);
                if(screenEndTransition(deltaTime)){
                    transitionState = TRANSITION_OFF;
                    resetTransition();
                }
                break;
        }

        BeginDrawing();
            ClearBackground(BLACK);
            if(screenLoaded) gScreens[current].Draw(game, deltaTime);
            if(transitionState != TRANSITION_OFF) drawTransition();
        EndDrawing();
    }

    gScreens[current].Unload(game);
    Game_Unload(game);

    CloseWindow();

    printf("\n");
    printf("|| =========================== Ending Raylib =========================== ||\n");
    return 0;
}