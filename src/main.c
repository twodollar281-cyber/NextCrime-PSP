#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

PSP_MODULE_INFO("NextCrime PSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define BUF_WIDTH 512
#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 272
#define LIST_SIZE (256 * 1024)

static unsigned int __attribute__((aligned(16))) display_list[LIST_SIZE];

typedef struct { unsigned int color; float x, y, z; } Vertex;
typedef struct { float x, z, w, h, d; unsigned int color; } Building;

static float player_x = 0.0f, player_z = 0.0f, player_yaw = 0.0f;

static const Vertex cube_vertices[] = {
    {0xff3030e0,-1,-1,1},{0xff3030e0,1,-1,1},{0xff5050ff,1,1,1},
    {0xff3030e0,-1,-1,1},{0xff5050ff,1,1,1},{0xff5050ff,-1,1,1},
    {0xff20a050,1,-1,-1},{0xff20a050,-1,-1,-1},{0xff40d070,-1,1,-1},
    {0xff20a050,1,-1,-1},{0xff40d070,-1,1,-1},{0xff40d070,1,1,-1},
    {0xff2080b0,-1,-1,-1},{0xff2080b0,-1,-1,1},{0xff40a0d0,-1,1,1},
    {0xff2080b0,-1,-1,-1},{0xff40a0d0,-1,1,1},{0xff40a0d0,-1,1,-1},
    {0xffa06020,1,-1,1},{0xffa06020,1,-1,-1},{0xffd09040,1,1,-1},
    {0xffa06020,1,-1,1},{0xffd09040,1,1,-1},{0xffd09040,1,1,1},
    {0xff50a0e0,-1,1,1},{0xff50a0e0,1,1,1},{0xff80c0ff,1,1,-1},
    {0xff50a0e0,-1,1,1},{0xff80c0ff,1,1,-1},{0xff80c0ff,-1,1,-1},
    {0xff303030,-1,-1,-1},{0xff303030,1,-1,-1},{0xff404040,1,-1,1},
    {0xff303030,-1,-1,-1},{0xff404040,1,-1,1},{0xff404040,-1,-1,1}
};

static void draw_box(float x, float y, float z, float sx, float sy, float sz, unsigned int color) {
    Vertex verts[sizeof(cube_vertices)/sizeof(cube_vertices[0])];
    unsigned int i;
    for (i = 0; i < sizeof(cube_vertices)/sizeof(cube_vertices[0]); ++i) {
        verts[i].color = color;
        verts[i].x = cube_vertices[i].x;
        verts[i].y = cube_vertices[i].y;
        verts[i].z = cube_vertices[i].z;
    }
    {
        ScePspFVector3 pos = {x,y,z}, scl = {sx,sy,sz};
        sceGumPushMatrix();
        sceGumTranslate(&pos);
        sceGumScale(&scl);
        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                        sizeof(verts)/sizeof(verts[0]), NULL, verts);
        sceGumPopMatrix();
    }
}

static void draw_building(const Building *b) {
    float y = b->h;
    draw_box(b->x, y, b->z, b->w, b->h, b->d, b->color);
    draw_box(b->x, y + b->h + 0.12f, b->z, b->w + 0.12f, 0.12f, b->d + 0.12f, 0xff343b46);
    /* Simple bright facade windows on the street-facing side. */
    {
        int row, col;
        for (row = 0; row < (int)(b->h / 1.3f) && row < 5; ++row) {
            for (col = -1; col <= 1; ++col) {
                draw_box(b->x + col * (b->w * 0.48f), 1.0f + row * 1.25f,
                         b->z + b->d + 0.025f, 0.22f, 0.28f, 0.035f, 0xff78b6ce);
            }
        }
    }
}

static void draw_tree(float x, float z) {
    draw_box(x, 1.0f, z, 0.22f, 1.0f, 0.22f, 0xff49301d);
    draw_box(x, 2.35f, z, 0.95f, 0.95f, 0.95f, 0xff286b35);
    draw_box(x, 3.05f, z, 0.62f, 0.62f, 0.62f, 0xff398747);
}

static void draw_lamp(float x, float z) {
    draw_box(x, 2.1f, z, 0.09f, 2.1f, 0.09f, 0xff35383b);
    draw_box(x, 4.25f, z, 0.48f, 0.10f, 0.18f, 0xffffdf91);
}

static void setup_gu(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, display_list);
    sceGuDrawBuffer(GU_PSM_8888, (void*)0, BUF_WIDTH);
    sceGuDispBuffer(SCREEN_WIDTH, SCREEN_HEIGHT, (void*)0x88000, BUF_WIDTH);
    sceGuDepthBuffer((void*)0x110000, BUF_WIDTH);
    sceGuOffset(2048-(SCREEN_WIDTH/2), 2048-(SCREEN_HEIGHT/2));
    sceGuViewport(2048,2048,SCREEN_WIDTH,SCREEN_HEIGHT);
    sceGuDepthRange(65535,0);
    sceGuScissor(0,0,SCREEN_WIDTH,SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuFinish();
    sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

int main(void) {
    static const Building buildings[] = {
        {-15,-17,3.8f,5.0f,4.0f,0xff59616d},
        { 15,-18,4.5f,7.0f,4.2f,0xff765b4d},
        {-18, 15,3.5f,4.2f,4.0f,0xff526b78},
        { 17, 16,4.0f,6.0f,4.5f,0xff78634f},
        {-29,-20,3.0f,3.5f,3.5f,0xff665d70},
        { 29,-20,3.0f,4.0f,3.5f,0xff52685b},
        {-29, 20,3.0f,5.0f,3.5f,0xff6e6254},
        { 29, 20,3.0f,4.5f,3.5f,0xff596778},
        {-15, 31,4.0f,6.0f,4.0f,0xff735b57},
        { 15, 31,4.0f,5.0f,4.0f,0xff53616d}
    };
    int i;
    SceCtrlData pad;
    pspDebugScreenInit();
    setup_gu();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    for (;;) {
        sceCtrlReadBufferPositive(&pad,1);
        {
            const float move = 0.13f, turn = 0.045f;
            if (pad.Buttons & PSP_CTRL_LEFT) player_yaw -= turn;
            if (pad.Buttons & PSP_CTRL_RIGHT) player_yaw += turn;
            if (pad.Buttons & PSP_CTRL_UP) {
                player_x += sinf(player_yaw)*move;
                player_z -= cosf(player_yaw)*move;
            }
            if (pad.Buttons & PSP_CTRL_DOWN) {
                player_x -= sinf(player_yaw)*move;
                player_z += cosf(player_yaw)*move;
            }
        }

        sceGuStart(GU_DIRECT,display_list);
        sceGuClearColor(0xff8799a8);
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(55.0f,16.0f/9.0f,0.5f,250.0f);
        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        {
            ScePspFVector3 eye = {player_x-sinf(player_yaw)*9.0f,6.0f,player_z+cosf(player_yaw)*9.0f};
            ScePspFVector3 target = {player_x,1.0f,player_z};
            ScePspFVector3 up = {0.0f,1.0f,0.0f};
            sceGumLookAt(&eye,&target,&up);
        }
        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        /* City ground, two crossing roads, pavements and lane markings. */
        draw_box(0,-0.35f,0,65.0f,0.25f,65.0f,0xff52734b);
        draw_box(0,-0.08f,0,65.0f,0.08f,5.0f,0xff30343a);
        draw_box(0,-0.07f,0,5.0f,0.08f,65.0f,0xff30343a);
        draw_box(0,0.02f,6.1f,65.0f,0.10f,1.0f,0xff999b9b);
        draw_box(0,0.02f,-6.1f,65.0f,0.10f,1.0f,0xff999b9b);
        draw_box(6.1f,0.02f,0,1.0f,0.10f,65.0f,0xff999b9b);
        draw_box(-6.1f,0.02f,0,1.0f,0.10f,65.0f,0xff999b9b);
        for (i = -5; i <= 5; ++i) {
            draw_box(i*5.0f,0.015f,0,1.25f,0.025f,0.10f,0xffe6dfb0);
            draw_box(0,0.015f,i*5.0f,0.10f,0.025f,1.25f,0xffe6dfb0);
        }

        for (i = 0; i < (int)(sizeof(buildings)/sizeof(buildings[0])); ++i)
            draw_building(&buildings[i]);

        draw_tree(-8,-10); draw_tree(8,-10);
        draw_tree(-8,10); draw_tree(8,10);
        draw_tree(-24,-10); draw_tree(24,-10);
        draw_tree(-24,10); draw_tree(24,10);
        draw_lamp(-7,-7); draw_lamp(7,-7);
        draw_lamp(-7,7); draw_lamp(7,7);

        /* Simple visible player placeholder: jacket, trousers and head. */
        draw_box(player_x,0.95f,player_z,0.38f,0.58f,0.25f,0xff263f72);
        draw_box(player_x,1.75f,player_z,0.27f,0.27f,0.27f,0xffc99470);
        draw_box(player_x,0.28f,player_z-0.12f,0.14f,0.30f,0.15f,0xff25252b);
        draw_box(player_x,0.28f,player_z+0.12f,0.14f,0.30f,0.15f,0xff25252b);

        sceGuFinish();
        sceGuSync(0,0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();

        pspDebugScreenSetXY(1,1);
        pspDebugScreenSetTextColor(0xffffffff);
        pspDebugScreenPrintf("NEXTCRIME PSP - CITY BLOCKOUT\n");
        pspDebugScreenPrintf("D-PAD: MOVE / TURN\n");
        pspDebugScreenPrintf("Position: %.1f, %.1f\n",player_x,player_z);
        pspDebugScreenPrintf("Build 0.2 - first city district");
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
