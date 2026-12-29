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

static void draw_cube(float x, float y, float z, float scale) {
    ScePspFVector3 pos = {x,y,z}, scl = {scale,scale,scale};
    sceGumPushMatrix();
    sceGumTranslate(&pos);
    sceGumScale(&scl);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    sizeof(cube_vertices)/sizeof(cube_vertices[0]), NULL, cube_vertices);
    sceGumPopMatrix();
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
    pspDebugScreenInit();
    setup_gu();
    SceCtrlData pad;
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    for (;;) {
        sceCtrlReadBufferPositive(&pad,1);
        const float move = 0.10f, turn = 0.045f;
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

        sceGuStart(GU_DIRECT,display_list);
        sceGuClearColor(0xff657b91);
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(55.0f,16.0f/9.0f,0.5f,250.0f);
        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        {
            ScePspFVector3 eye = {player_x-sinf(player_yaw)*8.0f,5.0f,player_z+cosf(player_yaw)*8.0f};
            ScePspFVector3 target = {player_x,1.0f,player_z};
            ScePspFVector3 up = {0.0f,1.0f,0.0f};
            sceGumLookAt(&eye,&target,&up);
        }
        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        draw_cube(player_x,-1.25f,player_z,20.0f);
        draw_cube(-8.0f,3.0f,-14.0f,3.0f);
        draw_cube(7.0f,4.0f,-18.0f,4.0f);
        draw_cube(-16.0f,2.0f,4.0f,2.5f);
        draw_cube(15.0f,5.0f,8.0f,5.0f);
        draw_cube(player_x,0.8f,player_z,0.55f);

        sceGuFinish();
        sceGuSync(0,0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();

        pspDebugScreenSetXY(1,1);
        pspDebugScreenSetTextColor(0xffffffff);
        pspDebugScreenPrintf("NEXTCRIME: PSP - 3D CITY TEST\n");
        pspDebugScreenPrintf("D-PAD: MOVE / TURN\n");
        pspDebugScreenPrintf("Position: %.1f, %.1f\n",player_x,player_z);
        pspDebugScreenPrintf("Prototype 0.1");
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
