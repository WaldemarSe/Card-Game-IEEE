#include "screen.h"

#include <stdio.h>
#include <raymath.h>

#include <delimiters.h>

#include <button.h>
#include <imageObject.h>
#include <gif.h>
#include <textObject.h>

#include <slider.h>

#include "campo.h"
#include "jogador.h"

#include "campoInterface.h"
#include "cartainterface.h"
#include "maoInterface.h"
#include "turnBanner.h"

#define TRANSPARENT (Color){0, 0, 0, 0}

// Turnos: o jogador joga/ataca ate' apertar "Terminar turno"; depois o inimigo ataca, avanca e joga uma carta.
typedef enum {
    TURN_PLAYER_BANNER = 0, // Banner "SEU TURNO" tocando (ainda sem controle)
    TURN_PLAYER,
    TURN_ENEMY_BANNER,      // Banner "TURNO DO INIMIGO" tocando
    TURN_ENEMY_ATTACK,      // Cartas inimigas da frente atacando (animacao) e depois dano aplicado
    TURN_ENEMY_PLAY,        // Inimigo avanca suas cartas e coloca uma nova no campo
    TURN_VICTORY,
    TURN_DEFEAT
} Turn;

#define COLOR_PLAYER_TURN (Color){80, 200, 255, 255}
#define COLOR_ENEMY_TURN  (Color){255, 70, 80, 255}

#define ENEMY_STEP_DELAY 0.2f   // Pausa curta entre as etapas do turno do inimigo

static Jogador jogador = NULL;
static Jogador inimigo = NULL;

static Campo campo = NULL;

static Field field = NULL;

static Hand hand = NULL;

static Button backBtn = NULL;
static Button endTurnBtn = NULL;

static TextObject guidelinesTxt = NULL;
static Slider guidelinesSlider = NULL;

static TurnBanner banner = NULL;

static Turn turn = TURN_PLAYER_BANNER;
static float turnTimer = 0.0f;

static Gif backgroundGif = NULL;

static void SetPlayerControl(bool enabled){
    Field_SetInteractive(field, enabled);
    Hand_SetInteractive(hand, enabled);
}

static void Init(Game game){
    // UNUSED(game);

    backgroundGif = Gif_Init("./assets/sprites/swirl-loop.gif", 15.0f);

    ////////////////////////////////
    backBtn = Button_Init("Voltar", 50, Vector2Zero(), WHITE, TRANSPARENT, RED, TRANSPARENT);
    Button_AssignTrueTypeFont(backBtn, Game_GetFont(game));

    // Botao de terminar o turno: ao lado direito do campo
    endTurnBtn = Button_Init("Terminar turno", 30, Vector2Zero(), WHITE, TRANSPARENT, RED, TRANSPARENT);
    Button_AssignTrueTypeFont(endTurnBtn, Game_GetFont(game));
    Button_CentralizeOnPoint(endTurnBtn, (Vector2){CENTER.x + SCREEN_WIDTH / 4.0f + 150.0f, CENTER.y});

    Rectangle sliderRec = {SCREEN_WIDTH - 80, SCREEN_HEIGHT / 1.2f, 60.0f, 5.0f};
    guidelinesSlider = Slider_Init(sliderRec, 10.0f);
    Slider_SetValue(guidelinesSlider, 1.0f);

    ////////////////////////////////

    jogador = criarJogador(10);

    bool suc = carregarBaralho(jogador, true, "./assets/data/cartas.json");
    if(!suc) printf("\n\nErro ao carregar baralho :(\n\n");

    embaralharBaralho(jogador);

    printBaralho(jogador);

    inimigo = criarJogador(10);

    suc = carregarBaralho(inimigo, false, "./assets/data/cartas.json");
    if(!suc) printf("\n\nErro ao carregar baralho :(\n\n");

    embaralharBaralho(inimigo);

    printBaralho(inimigo);

    ///////////////////////////////////////////////////////

    campo = criarCampo();

    // Mao inicial do jogador: 2 cartas (uma nova a cada turno). O inimigo ja' comeca com uma carta no campo.
    for(int i = 0; i < 2; i++){
        suc = comprarCarta(jogador);
        if(!suc) printf("\n\nErro ao comprar carta do jogador :(\n\n");
    }
    suc = comprarCarta(inimigo);
    if(!suc) printf("\n\nErro ao comprar carta do inimigo :(\n\n");

    Lista iMao = getMaoJogador(inimigo);

    Carta carta = removerInicio(iMao);
    adicionarCarta(campo, carta, 2);

    Rectangle fieldRec = {CENTER.x - SCREEN_WIDTH / 3.0f, CENTER.y - SCREEN_HEIGHT / 3.0f, SCREEN_WIDTH / 1.5f, SCREEN_HEIGHT / 1.5f};
    field = Field_Init(fieldRec, (Texture2D){0}, 10);

    Field_AssignMatrixObject(field, campo, getCartaFromPos, 3, 4);

    // Mao do jogador: leque abaixo do campo
    Rectangle handArea = {fieldRec.x, fieldRec.y + fieldRec.height, fieldRec.width, SCREEN_HEIGHT - (fieldRec.y + fieldRec.height)};
    hand = Hand_Init(handArea, getMaoJogador(jogador), field);

    // Banner de troca de turno (a partida comeca com ele)
    banner = Banner_Init(Game_GetFont(game));
    SetPlayerControl(false);
    Field_SetAccent(field, COLOR_PLAYER_TURN);
    Banner_Show(banner, "SEU TURNO", COLOR_PLAYER_TURN);

    turn = TURN_PLAYER_BANNER;
    turnTimer = 0.0f;
}

static bool EnemyHasCards(){
    for(int i = 0; i < 3; i++){
        for(int j = 0; j < 4; j++){
            Carta c = getCartaFromPos(campo, i, j);
            if(c != NULL && !getPlayerFlag(c)) return true;
        }
    }
    return !isListaVazia(getMaoJogador(inimigo)) || !isListaVazia(getBaralhoJogador(inimigo));
}

static void StartEnemyTurn(){
    SetPlayerControl(false);

    Field_SetAccent(field, COLOR_ENEMY_TURN);
    Banner_Show(banner, "TURNO DO INIMIGO", COLOR_ENEMY_TURN);

    turn = TURN_ENEMY_BANNER;
    turnTimer = 0.0f;
}

// Inimigo compra uma carta e a coloca em uma coluna livre da linha dele.
static void EnemyPlayCard(){
    if(!comprarCarta(inimigo)) return;

    int freeCols[4];
    int count = 0;
    for(int j = 0; j < 4; j++) if(getCartaFromPos(campo, 0, j) == NULL) freeCols[count++] = j;

    Lista iMao = getMaoJogador(inimigo);
    Carta carta = removerInicio(iMao);
    if(carta == NULL) return;

    if(count == 0 || !Field_PlaceCard(field, carta, freeCols[rand() % count], (Vector2){CENTER.x, -80.0f})){
        inserirInicio(iMao, carta); // Sem espaco: guarda na mao
    }
}

static void UpdateTurn(float deltaTime){
    turnTimer += deltaTime;

    switch(turn){
        case TURN_PLAYER:
            if(getVidaJogador(jogador) <= 0){ turn = TURN_DEFEAT; SetPlayerControl(false); break; }
            if(!Field_IsBusy(field) && !EnemyHasCards()){ turn = TURN_VICTORY; SetPlayerControl(false); break; }

            if(!Field_IsBusy(field) && Button_isPressedByMouse(endTurnBtn)) StartEnemyTurn();
            break;

        case TURN_ENEMY_BANNER:
            if(Banner_IsPlaying(banner)) break;

            Field_BeginLogicStep(field);
            Field_PlayEnemyAttackAnimations(field);

            turn = TURN_ENEMY_ATTACK;
            turnTimer = 0.0f;
            break;

        case TURN_ENEMY_ATTACK:
            if(turnTimer < ENEMY_STEP_DELAY || Field_IsBusy(field)) break;

            oponenteAtaque(campo, jogador);
            Field_EndLogicStep(field);

            if(getVidaJogador(jogador) <= 0){ turn = TURN_DEFEAT; break; }

            moverCartas(campo);
            EnemyPlayCard();

            turn = TURN_ENEMY_PLAY;
            turnTimer = 0.0f;
            break;

        case TURN_ENEMY_PLAY:
            if(turnTimer < ENEMY_STEP_DELAY || Field_IsBusy(field)) break;

            comprarCarta(jogador);

            Field_SetAccent(field, COLOR_PLAYER_TURN);
            Banner_Show(banner, "SEU TURNO", COLOR_PLAYER_TURN);

            turn = TURN_PLAYER_BANNER;
            turnTimer = 0.0f;
            break;

        case TURN_PLAYER_BANNER:
            if(Banner_IsPlaying(banner)) break;

            SetPlayerControl(true);
            turn = TURN_PLAYER;
            turnTimer = 0.0f;
            break;

        case TURN_VICTORY:
        case TURN_DEFEAT:
            break;
    }
}

static void Update(Game game, float deltaTime){
    UNUSED(game);
    UNUSED(deltaTime);

    Vector2 mousePos = GetMousePosition();
    Vector2 mouseDelta = GetMouseDelta();

    Gif_Update(backgroundGif, deltaTime);
    Field_Update(field, deltaTime);
    Hand_Update(hand, deltaTime);

    UpdateTurn(deltaTime);

    Banner_Update(banner, deltaTime);
    Slider_Update(guidelinesSlider, mousePos, mouseDelta);
    
    float transparencyValue = Slider_GetValue(guidelinesSlider);
    Field_SetTransparencyValue(field, transparencyValue);

    if(Button_isPressedByMouse(backBtn)) ChangeScreen(MENUSCREEN);
}

static void Draw(Game game, float deltaTime){
    UNUSED(game);
    UNUSED(deltaTime);

    Gif_Draw(backgroundGif);
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0, 0, 0, 120});

    // Fundo: degrade escuro + brilho na cor do turno atras do campo
    Color glow = (turn >= TURN_ENEMY_BANNER && turn <= TURN_ENEMY_PLAY) ? COLOR_ENEMY_TURN : COLOR_PLAYER_TURN;
    DrawCircleGradient((int)CENTER.x, (int)CENTER.y, 100.0f, Fade(glow, 0.50f), Fade(glow, 0.0f));
    DrawCircleGradient((int)CENTER.x, (int)CENTER.y, SCREEN_WIDTH / 1.8f, TRANSPARENT, Fade(BLACK, 0.9f));

    Field_Draw(field);

    // Base escura da mao
    DrawRectangleGradientV(0, (int)(CENTER.y + SCREEN_HEIGHT / 4.0f), SCREEN_WIDTH, SCREEN_HEIGHT / 4, Fade(BLACK, 0.0f), Fade(BLACK, 0.85f));

    Hand_Draw(hand);
    Button_Draw(backBtn);

    // Painel do turno (lado direito do campo)
    int panelX = (int)(CENTER.x + SCREEN_WIDTH / 4.0f + 150.0f);
    if(turn == TURN_PLAYER || turn == TURN_PLAYER_BANNER){
        if(turn == TURN_PLAYER) Button_Draw(endTurnBtn);
    }
    else if(turn == TURN_VICTORY || turn == TURN_DEFEAT){
        const char* msg = (turn == TURN_VICTORY) ? "VITORIA!" : "DERROTA";
        DrawText(msg, panelX - MeasureText(msg, 36) / 2, (int)CENTER.y - 18, 36, (turn == TURN_VICTORY) ? GREEN : RED);
    }

    DrawText(TextFormat("Vida: %d", getVidaJogador(jogador)), 20, SCREEN_HEIGHT - 40, 28, WHITE);

    Slider_Draw(guidelinesSlider);

    Banner_Draw(banner, deltaTime);
}

static void Unload(Game game){
    UNUSED(game);

    Lista cartasCampo = liberarCampo(campo);
    destroiLista(cartasCampo, runExtra, killCarta);
    liberarJogador(jogador);
    Button_Free(backBtn);
    Button_Free(endTurnBtn);
    Hand_Free(hand);
    Banner_Free(banner);
    Gif_Free(backgroundGif);

    Slider_Free(guidelinesSlider);
}

Screen GameScreen = { Init, Update, Draw, Unload };