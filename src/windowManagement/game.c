#include "game.h"

#include <stdlib.h>

#include <types.h>

typedef struct Resources{
    Font font; // Pra caso tenha mais coisas...
} Resources;

typedef struct GameStr{
    Resources res;
} GameStr;

Game Game_Load(){
    GameStr* g = (GameStr*)malloc(sizeof(GameStr));
    if(checkAllocation(g, "Game Window Resource Manager")) return NULL;

    // g->res.font = LoadFontEx("./assets/sprites/KiwiSoda.ttf", 40, NULL, 0);
    
    Image img = LoadImage("./assets/sprites/fonte-carta-1.png");
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageColorReplace(&img, BLACK, BLANK);

    g->res.font = LoadFontFromImage(img, WHITE, 32);
    UnloadImage(img);

    SetTextureFilter(g->res.font.texture, TEXTURE_FILTER_POINT);

    return g;
}

Font* Game_GetFont(Game game){
    GameStr* g = (GameStr*)game;
    return &g->res.font;
}

void Game_Unload(Game game){
    GameStr* g = (GameStr*)game;
    UnloadFont(g->res.font);
}