#include <citro3d.h>
#include <citro2d.h>
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_FORMAT(GX_PIXFMT_RGB8) | GX_TRANSFER_IN_FORMAT(GX_PIXFMT_RGB8))

// Control Schemes
typedef enum {
    SCHEME_DUAL_STICK = 0,
    SCHEME_HYBRID_TOUCH = 1,
    SCHEME_ALT_TOUCH = 2
} ControlScheme;

// Hand States
typedef enum {
    HAND_FREE = 0,
    HAND_SURFACE = 1,
    HAND_GRABBING = 2,
    HAND_WALL_GRAB = 3
} HandState;

// Persistent Settings Structure
typedef struct {
    float armSpeedSens;
    float armReachDist;
    float cStickBoost;
    float stickDeadzone;
    float gyroSens;
    int controlScheme;
    int autoResetMode;
    int stickSwap;
    int dpadTurnMode;
    int fovMode;
    int handSkin;
    int ballSkin;
    int totalGoals;
} GameSettings;

static GameSettings settings = {
    .armSpeedSens = 1.0f,
    .armReachDist = 1.0f,
    .cStickBoost = 1.5f,
    .stickDeadzone = 0.15f,
    .gyroSens = 1.0f,
    .controlScheme = SCHEME_DUAL_STICK,
    .autoResetMode = 0,
    .stickSwap = 0,
    .dpadTurnMode = 0,
    .fovMode = 0,
    .handSkin = 0,
    .ballSkin = 0,
    .totalGoals = 0
};

static DVLB_s* vshader_dvlb;
static shaderProgram_s program;
static C3D_Mtx projection;

// Textures
static C3D_Tex texFloor, texBlock, texRamp, texHand, texBall;

// Player & Physics state
static float playerPos[3] = {0.0f, 2.0f, 0.0f};
static float playerVel[3] = {0.0f, 0.0f, 0.0f};
static float camYaw = 0.0f;
static float camPitch = 0.0f;

// Hands
static float leftHandPos[3] = {-0.4f, 1.5f, -0.5f};
static float rightHandPos[3] = {0.4f, 1.5f, -0.5f};
static HandState leftState = HAND_FREE;
static HandState rightState = HAND_FREE;

// Ball
static float ballPos[3] = {0.0f, 1.0f, -2.0f};
static float ballVel[3] = {0.0f, 0.0f, 0.0f};
static bool ballGrabbed = false;
static int ballOwner = 0; // 0=none, 1=left, 2=right

// GUI & Menu state
static bool menuOpen = false;
static int menuSelection = 0;
static float slapVignetteTimer = 0.0f;
static bool goalFlashed = false;
static int goalFlashTimer = 0;

// Save / Load settings to SD Card
void saveSettings() {
    FILE* f = fopen("sdmc:/gt3ds_save.bin", "wb");
    if (f) {
        fwrite(&settings, sizeof(GameSettings), 1, f);
        fclose(f);
    }
}

void loadSettings() {
    FILE* f = fopen("sdmc:/gt3ds_save.bin", "rb");
    if (f) {
        fread(&settings, sizeof(GameSettings), 1, f);
        fclose(f);
    }
}

// Generate procedural 32x32 textures in memory
void generateProceduralTextures() {
    u32* buf = (u32*)malloc(32 * 32 * sizeof(u32));

    // 1. Floor
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            bool dark = ((x / 4 + y / 4) % 2 == 0);
            buf[y * 32 + x] = dark ? 0xFF228B22 : 0xFF32CD32;
        }
    }
    C3D_TexInit(&texFloor, 32, 32, GPU_RGBA8);
    C3D_TexUpload(&texFloor, buf);

    // 2. Block/Walls
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            bool border = (x == 0 || x == 31 || y == 0 || y == 31);
            buf[y * 32 + x] = border ? 0xFF555555 : 0xFF888888;
        }
    }
    C3D_TexInit(&texBlock, 32, 32, GPU_RGBA8);
    C3D_TexUpload(&texBlock, buf);

    // 3. Ramp
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            bool line = (y % 8 == 0);
            buf[y * 32 + x] = line ? 0xFF3B2F2F : 0xFF8B4513;
        }
    }
    C3D_TexInit(&texRamp, 32, 32, GPU_RGBA8);
    C3D_TexUpload(&texRamp, buf);

    // 4. Hands
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            buf[y * 32 + x] = ((x + y) % 6 < 3) ? 0xFFD2B48C : 0xFF8B4513;
        }
    }
    C3D_TexInit(&texHand, 32, 32, GPU_RGBA8);
    C3D_TexUpload(&texHand, buf);

    // 5. Ball
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            bool chk = ((x / 8 + y / 8) % 2 == 0);
            buf[y * 32 + x] = chk ? 0xFF0045FF : 0xFF007FFF;
        }
    }
    C3D_TexInit(&texBall, 32, 32, GPU_RGBA8);
    C3D_TexUpload(&texBall, buf);

    free(buf);
}

int main(int argc, char** argv) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    consoleInit(GFX_BOTTOM, NULL);

    loadSettings();

    C3D_RenderTarget* target = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(target, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);

    // Modern Shader Loading Routine
    FILE* f = fopen("vshader.v.pica", "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        u32* shaderBuf = (u32*)linearAlloc(size);
        fread(shaderBuf, 1, size, f);
        fclose(f);
        vshader_dvlb = DVLB_ParseFile(shaderBuf, size);
    }
    
    shaderProgramInit(&program);
    C3D_BindProgram(&program);

    generateProceduralTextures();
    hidGyroscopeEnable();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();
        touchPosition touch;
        hidTouchRead(&touch);

        if (kDown & KEY_START) break;

        // Toggle GUI Menu in Touch schemes
        if ((settings.controlScheme != SCHEME_DUAL_STICK) && (kDown & KEY_TOUCH)) {
            if (touch.px >= 320 && touch.py <= 40) {
                menuOpen = !menuOpen;
            } else if (menuOpen) {
                // Menu item clicks for sliders and toggles
                if (touch.py > 50 && touch.py < 80) {
                    if (touch.px < 200) settings.armSpeedSens = fmaxf(0.5f, settings.armSpeedSens - 0.25f);
                    else settings.armSpeedSens = fminf(2.0f, settings.armSpeedSens + 0.25f);
                } else if (touch.py >= 80 && touch.py < 110) {
                    if (touch.px < 200) settings.armReachDist = fmaxf(0.8f, settings.armReachDist - 0.1f);
                    else settings.armReachDist = fminf(1.4f, settings.armReachDist + 0.1f);
                } else if (touch.py >= 110 && touch.py < 140) {
                    settings.controlScheme = (settings.controlScheme + 1) % 3;
                } else if (touch.py >= 140 && touch.py < 170) {
                    settings.autoResetMode = !settings.autoResetMode;
                }
                saveSettings();
            }
        }

        // Ball Summon on D-Pad Down tap (Corrected from KEY_DNDOWN)
        if (kDown & KEY_DDOWN) {
            ballPos[0] = rightHandPos[0];
            ballPos[1] = rightHandPos[1];
            ballPos[2] = rightHandPos[2];
            ballVel[0] = 0.0f; ballVel[1] = 0.0f; ballVel[2] = 0.0f;
        }

        // Camera Look via Gyro
        if (kDown & KEY_SELECT) {
            camYaw = 0.0f;
            camPitch = 0.0f;
        }

        angularRate gyroRate;
        hidGyroRead(&gyroRate); // Corrected pointer reference
        camYaw -= (float)gyroRate.y * 0.00005f * settings.gyroSens;
        camPitch -= (float)gyroRate.x * 0.00005f * settings.gyroSens;

        if (camPitch > 1.2f) camPitch = 1.2f;
        if (camPitch < -1.2f) camPitch = -1.2f;

        // Gravity & Physics update
        if (leftState != HAND_WALL_GRAB && rightState != HAND_WALL_GRAB) {
            playerVel[1] -= 0.008f;
        }
        playerPos[0] += playerVel[0];
        playerPos[1] += playerVel[1];
        playerPos[2] += playerVel[2];
        
        // Floor collision & Vignette decay
        if (playerPos[1] < 0.0f) {
            playerPos[1] = 0.0f;
            playerVel[1] = 0.0f;
            playerVel[0] *= 0.85f;
            playerVel[2] *= 0.85f;
            slapVignetteTimer = 1.0f;
        }
        if (slapVignetteTimer > 0.0f) slapVignetteTimer -= 0.05f;

        // Ball physics & Goal detection
        ballVel[1] -= 0.006f;
        ballPos[0] += ballVel[0];
        ballPos[1] += ballVel[1];
        ballPos[2] += ballVel[2];
        
        // Simple Goal Trigger check
        if (ballPos[1] < 2.6f && ballPos[1] > 2.2f && fabs(ballPos[0]) < 0.8f && fabs(ballPos[2] - (-3.0f)) < 0.8f && ballVel[1] < 0.0f) {
            settings.totalGoals++;
            goalFlashed = true;
            goalFlashTimer = 30;
            saveSettings();
            ballPos[1] = 2.0f;
        }

        if (ballPos[1] < 0.2f) {
            ballPos[1] = 0.2f;
            ballVel[1] = -ballVel[1] * 0.7f;
            ballVel[0] *= 0.8f;
            ballVel[2] *= 0.8f;
        }

        if (goalFlashTimer > 0) goalFlashTimer--;
        else goalFlashed = false;

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        u32 clearColor = goalFlashed ? 0xFFD700FF : 0x68B0FFFF;
        C3D_RenderTargetClear(target, C3D_CLEAR_COLOR | C3D_CLEAR_DEPTH, clearColor, 0);
        C3D_FrameEnd(0); // Corrected to pass sync flag
        
        // Debug Console Output (Bottom Screen)
        consoleClear();
        printf("\x1b[0;0H=== 3DS GORILLA TAG PROTOTYPE ===\n");
        printf("Scheme: %s | Goals: %d\n", settings.controlScheme == 0 ? "DUAL-STICK" : (settings.controlScheme == 1 ? "HYBRID" : "ALT"), settings.totalGoals);
        printf("Cam Yaw: %.2f | Pitch: %.2f\n", (double)camYaw, (double)camPitch);
        printf("Player Pos: %.1f, %.1f, %.1f\n", (double)playerPos[0], (double)playerPos[1], (double)playerPos[2]);
        printf("Arm Sens: %.2f | Reach: %.2f\n", (double)settings.armSpeedSens, (double)settings.armReachDist);
        printf("\n[Touch top-right for Settings GUI]");
        
        if (settings.controlScheme != SCHEME_DUAL_STICK) {
            printf("\x1b[13;0H[%s]", menuOpen ? "CLOSE SETTINGS" : "OPEN SETTINGS");
            if (menuOpen) {
                printf("\x1b[15;0H1. Arm Speed Sens: [ - ] %.2f [ + ]", (double)settings.armSpeedSens);
                printf("\x1b[16;0H2. Arm Reach Dist: [ - ] %.2f [ + ]", (double)settings.armReachDist);
                printf("\x1b[17;0H3. Scheme: < %s >", settings.controlScheme == 0 ? "DUAL" : (settings.controlScheme == 1 ? "HYBRID" : "ALT"));
                printf("\x1b[18;0H4. Auto-Reset Mode: [ %s ]", settings.autoResetMode ? "ON" : "OFF");
            }
        }
    }

    C3D_Fini();
    gfxExit();
    return 0;
}
