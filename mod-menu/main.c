#include <tamtypes.h>
#include <librac1/game.h>
#include <librac1/graphics.h>
#include <librac1/interop.h>
#include <librac1/moby.h>
#include <librac1/pad.h>
#include <librac1/ui.h>
#include <librac1/math.h>
#include <librac1/utils.h>

#define PAUSE_RENDER_HOOK 0x0021ab64
#define UI_RENDER_MENU ((void (*)(int))0x0028d080)
#define M1138_UPDATE_MENU_ITEM ((void (*)(Moby *))0x00309898)

#define PAUSE_ROW_COUNT 7
#define MOD_PAUSE_ROW_COUNT 8
#define MOD_PAUSE_ROW_SLOT 7
#define MOD_PAUSE_TITLE "Mod Menu"
#define MOD_PAUSE_COLOR_SELECTED 0x8000ffff
#define MOD_PAUSE_COLOR_NORMAL 0x80ffb080
#define MOD_ROOT_SLOT_TITLE 0
#define MOD_STATE_MAGIC 0x4d4d3033
static const int modRootFrameAnimIds[UI_MENU_MAX_ELEMENTS] = {
    185, 186, 187, 188, 189, 5, 6, 7, 8, 9, 10, 11, 12, 13
};

static UiMenu_t modRootMenu;
static UiElementBase_t modRootTitle;
static M1138_MenuItem_Pvar_t modRootTitleFrame;
static int modRootReady;
static int modRootLastHudBitsOn;
static UiMenuOption_t modPauseEntry;
static UiElementMenuOption_t modPauseElement;
static M1138_MenuItem_Pvar_t modPauseFrames[MOD_PAUSE_ROW_COUNT];
static VECTOR modPausePositions[MOD_PAUSE_ROW_COUNT];
static VECTOR modPauseUnk40s[MOD_PAUSE_ROW_COUNT];
static int modPauseSlotReady;
static int modPauseLayoutReady;

static void ensureModState(void)
{
    if (modStateMagic == MOD_STATE_MAGIC) {
        return;
    }

    modStateMagic = MOD_STATE_MAGIC;
    modRootReady = 0;
    modRootLastHudBitsOn = P1_PAD->hudBitsOn;
    modPauseSlotReady = 0;
    modPauseLayoutReady = 0;
}
static int isPauseMainMenu(UiMenu_t *menu)
{
    return menu && menu->menuId == UI_MENU_PAUSE_MAIN;
}

static u64 drawNoStockPauseLabel(UiElementMenuOption_t *element)
{
    (void)element;
    return UI_DRAW_RESULT_EXACT_SIZE;
}


static u64 drawNoElementText(UiElementBase_t *element)
{
    (void)element;
    return UI_DRAW_RESULT_EXACT_SIZE;
}

static void modSetVector(VECTOR output, float x, float z, float y)
{
    output[0] = x;
    output[1] = z;
    output[2] = y;
    output[3] = 1.0f;
}

static void modRectVectors(VECTOR tl, VECTOR tr, VECTOR bl, VECTOR br, float x, float y, float w, float h)
{
    modSetVector(tl, x, y, 0.0f);
    modSetVector(tr, x + w, y, 0.0f);
    modSetVector(bl, x, y + h, 0.0f);
    modSetVector(br, x + w, y + h, 0.0f);
}

static int modTextLength(const char *text)
{
    int length = 0;

    if (!text) {
        return 0;
    }
    while (text[length]) {
        length++;
    }
    return length;
}

static int modHudPressed(int mask)
{
    return (P1_PAD->hudBitsOn & mask) && !(modRootLastHudBitsOn & mask);
}

static void modRootBack(void)
{
    if (modRootMenu.pParent) {
        UI_CHANGE_TO_POINTER = modRootMenu.pParent;
    }
    modRootLastHudBitsOn = P1_PAD->hudBitsOn;
}

static u64 modRootUpdate(UiElementBase_t *element)
{
    (void)element;

    if (modHudPressed(PAD_REVERSED_TRIANGLE) || modHudPressed(PAD_REVERSED_START)) {
        modRootBack();
    }
    modRootLastHudBitsOn = P1_PAD->hudBitsOn;
    return 0;
}

static void modDrawTextCentered(int x, int y, int w, const char *text, u32 color)
{
    int length = modTextLength(text);
    int textWidth = length * 9;
    int textX = x + ((w - textWidth) / 2);

    FontPrintSmallSafe(textX + 1, y + 1, 0x80000000, text, length);
    FontPrintSmallSafe(textX, y, color, text, length);
}

static void modDrawTextLeft(int x, int y, const char *text, u32 color)
{
    int length = modTextLength(text);

    FontPrintSmallSafe(x + 1, y + 1, 0x80000000, text, length);
    FontPrintSmallSafe(x, y, color, text, length);
}

static u64 drawModRootTitle(UiElementBase_t *element)
{
    if (!element) {
        return 0;
    }

    modDrawTextCentered(element->screenX, element->screenY + ((element->windowH - 12) / 2), element->windowW, "Mod Menu", 0x80ffffff);
    return UI_DRAW_RESULT_EXACT_SIZE;
}
static void drawModPauseLabelOverlay(void)
{
    UiGlobals_t *ui;
    u32 color;
    int x;
    int y;
    int textWidth;

    ui = (UiGlobals_t *)UI_GLOBALS_ADDRESS;
    if (!isPauseMainMenu(ui->pActiveMenu) || !modPauseElement.base.pMoby) {
        return;
    }

    color = MOD_PAUSE_COLOR_NORMAL;
    if (ui->pActiveMenu->pSelectedElement == (UiElementBase_t *)&modPauseElement) {
        color = MOD_PAUSE_COLOR_SELECTED;
    }

    textWidth = (sizeof(MOD_PAUSE_TITLE) - 1) * 9;
    x = modPauseElement.base.screenX + ((modPauseElement.base.windowW - textWidth) / 2);
    y = modPauseElement.base.screenY + ((modPauseElement.base.windowH - 12) / 2);
    FontPrintSmallSafe(x + 1, y + 1, 0x80000000, MOD_PAUSE_TITLE, sizeof(MOD_PAUSE_TITLE) - 1);
    FontPrintSmallSafe(x, y, color, MOD_PAUSE_TITLE, sizeof(MOD_PAUSE_TITLE) - 1);
}

/* RAC1 VECTOR order is x,z,y: index 1 is Z, index 2 is Y. */
static void offsetFrame(M1138_MenuItem_Pvar_t *frame, float z, float y, int screenDy)
{
    int i;

    for (i = 0; i < 4; i++) {
        frame->point[i][1] += z;
        frame->point[i][2] += y;
    }
    frame->y += screenDy;
}

static void offsetVector(VECTOR vector, float z, float y)
{
    vector[1] += z;
    vector[2] += y;
}

static void createModRootElement(UiElementBase_t *element, M1138_MenuItem_Pvar_t *frame, float x, float y, float w, float h)
{
    VECTOR zero;

    modSetVector(zero, 0.0f, 0.0f, 0.0f);
    uiCreateBase(element, frame, zero, zero, zero, zero);
    uiFramePvarSetScreenRect(frame, (int)x, (int)y, (int)w, (int)h);
    element->screenX = (int)x;
    element->screenY = (int)y;
    element->windowW = (int)w;
    element->windowH = (int)h;
    element->pDraw = (void *)drawNoElementText;
}

static void prepareModRootMenu(UiPauseMenu_t *pause)
{
    int i;

    if (!pause) {
        return;
    }

    if (modRootReady) {
        modRootMenu.pParent = &pause->menu;
        return;
    }

    uiMenuInit(&modRootMenu, &pause->menu, UI_MENU_CUSTOM);

    createModRootElement(&modRootTitle, &modRootTitleFrame, 236.0f, 34.0f, 340.0f, 44.0f);
    modRootTitle.pUpdate = (void *)modRootUpdate;
    modRootTitle.pDraw = (void *)drawModRootTitle;
    modRootTitle.renderFlags = UI_ELEMENT_RENDER_DIRECT;

    for (i = 0; i < UI_MENU_MAX_ELEMENTS; i++) {
        modRootMenu.mobyAnimIds[i] = modRootFrameAnimIds[i];
    }
    uiMenuSetElement(&modRootMenu, MOD_ROOT_SLOT_TITLE, &modRootTitle);
    modRootMenu.pSelectedElement = &modRootTitle;
    modRootReady = 1;
}

static void drawModRootMenuOverlay(void)
{
    return;
}

static void addPauseMenuRow(UiStaticData_t *ui, UiPauseMenu_t *pause)
{
    if (!ui || !pause) {
        return;
    }
    if (!isPauseMainMenu(&pause->menu)) {
        return;
    }

    prepareModRootMenu(pause);

    if (!modPauseSlotReady) {
        modPauseEntry = pause->entries.goodies;
        modPauseElement = pause->optionElements[PAUSE_ROW_COUNT - 1];
        modPauseElement.pOption = &modPauseEntry;
        modPauseElement.pPreviousElement = &pause->optionElements[PAUSE_ROW_COUNT - 1];
        modPauseElement.pNextElement = 0;
        modPauseSlotReady = 1;
    }

    modPauseEntry.pNextMenu = &modRootMenu;
    pause->optionElements[PAUSE_ROW_COUNT - 1].pNextElement = &modPauseElement;
    pause->menu.pElements[MOD_PAUSE_ROW_SLOT] = (UiElementBase_t *)&modPauseElement;
    pause->menu.mobyAnimIds[MOD_PAUSE_ROW_SLOT] = pause->menu.mobyAnimIds[PAUSE_ROW_COUNT - 1];
    ui->frameEnables[MOD_PAUSE_ROW_SLOT] = 1;
}

static int cachePauseMenuLayout(UiGlobals_t *ui)
{
    M1138_MenuItem_Pvar_t *rowBeforeLast;
    M1138_MenuItem_Pvar_t *lastRow;
    float frameZ;
    float frameY;
    float posZ;
    float posY;
    int screenStep;
    int i;

    if (modPauseLayoutReady) {
        return 1;
    }

    for (i = 0; i < PAUSE_ROW_COUNT; i++) {
        if (!ui->uiMobys[i] || !ui->uiMobys[i]->pVar) {
            return 0;
        }
    }

    rowBeforeLast = (M1138_MenuItem_Pvar_t *)ui->uiMobys[PAUSE_ROW_COUNT - 2]->pVar;
    lastRow = (M1138_MenuItem_Pvar_t *)ui->uiMobys[PAUSE_ROW_COUNT - 1]->pVar;

    frameZ = lastRow->point[0][1] - rowBeforeLast->point[0][1];
    frameY = lastRow->point[0][2] - rowBeforeLast->point[0][2];
    posZ = ui->uiMobys[PAUSE_ROW_COUNT - 1]->position[1] - ui->uiMobys[PAUSE_ROW_COUNT - 2]->position[1];
    posY = ui->uiMobys[PAUSE_ROW_COUNT - 1]->position[2] - ui->uiMobys[PAUSE_ROW_COUNT - 2]->position[2];
    screenStep = lastRow->y - rowBeforeLast->y;
    if (screenStep <= 0) {
        screenStep = lastRow->h + 6;
    }

    if (fabsf(frameZ) < 0.001f && fabsf(frameY) < 0.001f) {
        frameZ = lastRow->point[2][1] - lastRow->point[0][1];
        frameY = lastRow->point[2][2] - lastRow->point[0][2];
        if (fabsf(frameZ) < 0.001f && fabsf(frameY) < 0.001f) {
            frameZ = lastRow->worldHeight;
        }
    }
    if (fabsf(posZ) < 0.001f && fabsf(posY) < 0.001f) {
        posZ = frameZ;
        posY = frameY;
    }

    for (i = 0; i < PAUSE_ROW_COUNT; i++) {
        modPauseFrames[i] = *(M1138_MenuItem_Pvar_t *)ui->uiMobys[i]->pVar;
        vector_copy(modPausePositions[i], ui->uiMobys[i]->position);
        vector_copy(modPauseUnk40s[i], ui->uiMobys[i]->unk_40);
        offsetFrame(&modPauseFrames[i], -(frameZ * 0.5f), -(frameY * 0.5f), -(screenStep / 2));
        offsetVector(modPausePositions[i], -(posZ * 0.5f), -(posY * 0.5f));
    }

    modPauseFrames[MOD_PAUSE_ROW_SLOT] = *lastRow;
    vector_copy(modPausePositions[MOD_PAUSE_ROW_SLOT], ui->uiMobys[PAUSE_ROW_COUNT - 1]->position);
    vector_copy(modPauseUnk40s[MOD_PAUSE_ROW_SLOT], ui->uiMobys[PAUSE_ROW_COUNT - 1]->unk_40);
    offsetFrame(&modPauseFrames[MOD_PAUSE_ROW_SLOT], frameZ * 0.5f, frameY * 0.5f, screenStep / 2);
    offsetVector(modPausePositions[MOD_PAUSE_ROW_SLOT], posZ * 0.5f, posY * 0.5f);

    modPauseLayoutReady = 1;
    return 1;
}

static void applyPauseMenuLayout(UiGlobals_t *ui, UiPauseMenu_t *pause)
{
    int i;

    if (!cachePauseMenuLayout(ui)) {
        return;
    }

    for (i = 0; i < MOD_PAUSE_ROW_COUNT; i++) {
        if (!ui->uiMobys[i]) {
            continue;
        }
        vector_copy(ui->uiMobys[i]->position, modPausePositions[i]);
        vector_copy(ui->uiMobys[i]->unk_40, modPauseUnk40s[i]);
        ui->uiMobys[i]->modeBits &= ~2;
        ui->uiMobys[i]->pUpdate = M1138_UPDATE_MENU_ITEM;
        uiFrameMobyUseCustomPoints(ui->uiMobys[i], &modPauseFrames[i]);
    }

    for (i = 0; i < PAUSE_ROW_COUNT; i++) {
        pause->optionElements[i].base.screenX = modPauseFrames[i].x;
        pause->optionElements[i].base.screenY = modPauseFrames[i].y;
        pause->optionElements[i].base.windowW = modPauseFrames[i].w;
        pause->optionElements[i].base.windowH = modPauseFrames[i].h;
    }

    modPauseElement.base.pMoby = ui->uiMobys[MOD_PAUSE_ROW_SLOT];
    modPauseElement.base.screenX = modPauseFrames[MOD_PAUSE_ROW_SLOT].x;
    modPauseElement.base.screenY = modPauseFrames[MOD_PAUSE_ROW_SLOT].y;
    modPauseElement.base.windowW = modPauseFrames[MOD_PAUSE_ROW_SLOT].w;
    modPauseElement.base.windowH = modPauseFrames[MOD_PAUSE_ROW_SLOT].h;
}

static void applyModRootFrameEnables(void)
{
    UiStaticData_t *ui;
    int i;

    ui = &UI_STATIC_DATA;
    for (i = 0; i < UI_MENU_MAX_ELEMENTS; i++) {
        ui->frameEnables[i] = 0;
    }

    ui->frameEnables[MOD_ROOT_SLOT_TITLE] = 1;
}

static void updateModRootMenu(void)
{
    if (UI_ACTIVE_POINTER != &modRootMenu) {
        return;
    }

    if ((P1_PAD->hudBitsOn & (PAD_REVERSED_TRIANGLE | PAD_REVERSED_START)) != 0) {
        modRootBack();
    }
}
static void updatePauseMenu(UiGlobals_t *ui)
{
    UiPauseMenu_t *pause;

    if (!isPauseMainMenu(ui->pActiveMenu)) {
        return;
    }

    pause = (UiPauseMenu_t *)ui->pActiveMenu;
    addPauseMenuRow(&UI_STATIC_DATA, pause);
    applyPauseMenuLayout(ui, pause);
}

void hookPauseRender(int index)
{
    UiGlobals_t *ui = (UiGlobals_t *)UI_GLOBALS_ADDRESS;

    if (index == 0) {
        if (UI_ACTIVE_POINTER == &modRootMenu) {
            updateModRootMenu();
            applyModRootFrameEnables();
        }
        else {
            updatePauseMenu(ui);
        }
    }

    UI_RENDER_MENU(index);
    if (index == 0) {
        drawModPauseLabelOverlay();
        drawModRootMenuOverlay();
    }
}

int main(void)
{
    UiStaticData_t *ui = &UI_STATIC_DATA;

    addPauseMenuRow(ui, &ui->menus.pauseMain);

    if (*(u32 *)PAUSE_RENDER_HOOK == 0x0c0a3420) {
        HOOK_JAL(PAUSE_RENDER_HOOK, &hookPauseRender);
    }

    return 0;
}
