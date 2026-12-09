#include "screen.h"

#include <stdio.h>

#include <delimiters.h>

#include "cartainterface.h"

/** TELA DE TESTE
 * 
 * Pode ser usada livremente, mas lembre-se de desmarcar na hora de fazer commit para evitar conflitos depois.
 * NOTA:    Variáveis usadas em múltiplas função devem ser declaradas como estáticas globalmente.
 * 
 * INIT:    Serve para inicalização de variáveis.
 * 
 * UPDATE:  Itens que requerem atualizações constantes (por frame), por ex: verificação de vida > 0.
 * 
 * DRAW:    Atualiza todo frame para desenhar na tela (caso deseje testar prints, coloque no INIT ou com um
 *              [if(keypressed(...) printf();] no UPDATE.).
 * 
 * UNLOAD:  Liberação de variáveis alocadas.
*/

#include <textObject.h>

// Exemplo de variável estática global para ser acessada em múltiplas partes do arquivo.
static TextObject txtTest = NULL;
static Font f = {0};

static void Init(Game game){
    UNUSED(game);
}

static void Update(Game game, float deltaTime){
    UNUSED(game);
    UNUSED(deltaTime);
}

static void Draw(Game game, float deltaTime){
    UNUSED(game);
    UNUSED(deltaTime);
}

static void Unload(Game game){
    UNUSED(game);
}

Screen TestScreen = { Init, Update, Draw, Unload };