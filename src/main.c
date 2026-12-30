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
#define PI 3.14159265358979323846f

static unsigned int __attribute__((aligned(16))) display_list[LIST_SIZE];

typedef struct { unsigned int color; float x, y, z; } Vertex;
typedef struct { float u, v; unsigned int color; float x, y, z; } TextureVertex;
static unsigned int __attribute__((aligned(16))) road_texture[32*32];
static int road_texture_ready = 0;
typedef struct { float x, z, w, h, d; unsigned int color; } Building;

static float player_x = 0.0f, player_z = 0.0f, player_yaw = 0.0f;
static float car_x = 0.0f, car_z = -5.2f, car_yaw = 0.0f;
static float car_speed = 0.0f;
static float car_steer = 0.0f;
static float wheel_roll = 0.0f;
static float car_pitch = 0.0f;
static float walk_phase = 0.0f;
static float npc_clock = 0.0f;
static float traffic_x = -15.0f;
static float traffic_z = 15.0f;
static int driving = 0;
static int story_stage = 0;
static float camera_x=0.0f,camera_y=4.0f,camera_z=8.0f;
static float camera_tx=0.0f,camera_ty=1.2f,camera_tz=0.0f;
static int camera_ready=0;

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


/* Faceted, tapered vehicle meshes: purpose-built geometry instead of a stack of cubes. */
static void draw_car_hull(void) {
    static const Vertex v[] = {
        {0xff741b24,-0.92f,0.45f,-1.72f},{0xff741b24,0.92f,0.45f,-1.72f},{0xff741b24,0.92f,0.45f,1.72f},
        {0xff741b24,-0.92f,0.45f,-1.72f},{0xff741b24,0.92f,0.45f,1.72f},{0xff741b24,-0.92f,0.45f,1.72f},
        {0xffa52b32,-0.91f,0.91f,-1.34f},{0xffa52b32,0.91f,0.91f,-1.34f},{0xffa52b32,0.91f,0.91f,1.42f},
        {0xffa52b32,-0.91f,0.91f,-1.34f},{0xffa52b32,0.91f,0.91f,1.42f},{0xffa52b32,-0.91f,0.91f,1.42f},
        {0xff8d2028,-0.92f,0.45f,-1.72f},{0xffa52b32,-0.91f,0.91f,-1.34f},{0xffa52b32,-0.91f,0.91f,1.42f},
        {0xff8d2028,-0.92f,0.45f,-1.72f},{0xffa52b32,-0.91f,0.91f,1.42f},{0xff741b24,-0.92f,0.45f,1.72f},
        {0xff8d2028,0.92f,0.45f,-1.72f},{0xffa52b32,0.91f,0.91f,1.42f},{0xffa52b32,0.91f,0.91f,-1.34f},
        {0xff8d2028,0.92f,0.45f,-1.72f},{0xff741b24,0.92f,0.45f,1.72f},{0xffa52b32,0.91f,0.91f,1.42f},
        {0xffa52b32,-0.91f,0.91f,-1.34f},{0xffa52b32,0.91f,0.91f,-1.34f},{0xffb33b3d,0.0f,1.02f,-1.48f},
        {0xffa52b32,-0.91f,0.91f,1.42f},{0xffb33b3d,0.0f,1.02f,1.52f},{0xffa52b32,0.91f,0.91f,1.42f}
    };
    sceGumDrawArray(GU_TRIANGLES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,
                    sizeof(v)/sizeof(v[0]),NULL,v);
}
static void draw_car_cabin_mesh(void) {
    static const Vertex v[] = {
        {0xff6e1822,-0.78f,0.98f,-0.82f},{0xff6e1822,0.78f,0.98f,-0.82f},{0xffa52b32,0.62f,1.58f,-0.38f},
        {0xff6e1822,-0.78f,0.98f,-0.82f},{0xffa52b32,0.62f,1.58f,-0.38f},{0xffa52b32,-0.62f,1.58f,-0.38f},
        {0xff6e1822,0.78f,0.98f,0.88f},{0xff6e1822,-0.78f,0.98f,0.88f},{0xffa52b32,-0.62f,1.58f,0.58f},
        {0xff6e1822,0.78f,0.98f,0.88f},{0xffa52b32,-0.62f,1.58f,0.58f},{0xffa52b32,0.62f,1.58f,0.58f},
        {0xff741b24,-0.78f,0.98f,-0.82f},{0xffa52b32,-0.62f,1.58f,-0.38f},{0xffa52b32,-0.62f,1.58f,0.58f},
        {0xff741b24,-0.78f,0.98f,-0.82f},{0xffa52b32,-0.62f,1.58f,0.58f},{0xff6e1822,-0.78f,0.98f,0.88f},
        {0xff741b24,0.78f,0.98f,-0.82f},{0xff6e1822,0.78f,0.98f,0.88f},{0xffa52b32,0.62f,1.58f,0.58f},
        {0xff741b24,0.78f,0.98f,-0.82f},{0xffa52b32,0.62f,1.58f,0.58f},{0xffa52b32,0.62f,1.58f,-0.38f},
        {0xffa52b32,-0.62f,1.58f,-0.38f},{0xffa52b32,0.62f,1.58f,-0.38f},{0xffa52b32,0.62f,1.58f,0.58f},
        {0xffa52b32,-0.62f,1.58f,-0.38f},{0xffa52b32,0.62f,1.58f,0.58f},{0xffa52b32,-0.62f,1.58f,0.58f}
    };
    sceGumDrawArray(GU_TRIANGLES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,
                    sizeof(v)/sizeof(v[0]),NULL,v);
}

static unsigned int shade_color(unsigned int color, float factor) {
    unsigned int a = color & 0xff000000u;
    unsigned int r = (unsigned int)((color & 0xffu) * factor);
    unsigned int g = (unsigned int)(((color >> 8) & 0xffu) * factor);
    unsigned int b = (unsigned int)(((color >> 16) & 0xffu) * factor);
    if (r > 255u) r = 255u;
    if (g > 255u) g = 255u;
    if (b > 255u) b = 255u;
    return a | (b << 16) | (g << 8) | r;
}

/* Faceted ellipsoids give people, foliage and street props rounded silhouettes
   while keeping the mesh small enough for the PSP. */
static void draw_ellipsoid(float x, float y, float z, float sx, float sy, float sz,
                           unsigned int color) {
    enum { RINGS = 8, SEGMENTS = 12, COUNT = RINGS * SEGMENTS * 6 };
    static Vertex base[COUNT];
    static float tones[COUNT];
    static int built = 0;
    Vertex v[COUNT];
    int i;
    if (!built) {
        int r, s, n = 0;
        for (r = 0; r < RINGS; ++r) {
            float p0 = PI * (float)r / (float)RINGS;
            float p1 = PI * (float)(r + 1) / (float)RINGS;
            for (s = 0; s < SEGMENTS; ++s) {
                float t0 = 2.0f * PI * (float)s / (float)SEGMENTS;
                float t1 = 2.0f * PI * (float)(s + 1) / (float)SEGMENTS;
                float x00=sinf(p0)*cosf(t0), y00=cosf(p0), z00=sinf(p0)*sinf(t0);
                float x10=sinf(p1)*cosf(t0), y10=cosf(p1), z10=sinf(p1)*sinf(t0);
                float x11=sinf(p1)*cosf(t1), y11=cosf(p1), z11=sinf(p1)*sinf(t1);
                float x01=sinf(p0)*cosf(t1), y01=cosf(p0), z01=sinf(p0)*sinf(t1);
                base[n]=(Vertex){0,x00,y00,z00}; tones[n++]=0.82f+0.18f*(y00>0.0f?y00:0.0f);
                base[n]=(Vertex){0,x10,y10,z10}; tones[n++]=0.84f+0.16f*(y10>0.0f?y10:0.0f);
                base[n]=(Vertex){0,x11,y11,z11}; tones[n++]=0.78f+0.14f*(x11>0.0f?x11:0.0f);
                base[n]=(Vertex){0,x00,y00,z00}; tones[n++]=0.82f;
                base[n]=(Vertex){0,x11,y11,z11}; tones[n++]=0.86f;
                base[n]=(Vertex){0,x01,y01,z01}; tones[n++]=0.86f;
            }
        }
        built = 1;
    }
    for (i=0;i<COUNT;++i) {
        v[i].color=shade_color(color,tones[i]);
        v[i].x=base[i].x; v[i].y=base[i].y; v[i].z=base[i].z;
    }
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){x,y,z});
    sceGumScale(&(ScePspFVector3){sx,sy,sz});
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    COUNT, NULL, v);
    sceGumPopMatrix();
}

static void draw_wheel(float x, float y, float z, float steer, float roll) {
    Vertex v[216];
    int i, n = 0;
    const int segments = 12;
    const float half = 0.19f, radius = 0.36f;
    for (i = 0; i < segments; ++i) {
        float a = (2.0f * PI * (float)i) / (float)segments;
        float b = (2.0f * PI * (float)(i + 1)) / (float)segments;
        float ay = cosf(a) * radius, az = sinf(a) * radius;
        float by = cosf(b) * radius, bz = sinf(b) * radius;
        float xl = -half, xr = half;
        v[n++] = (Vertex){0xff171a1e,xl,ay,az};
        v[n++] = (Vertex){0xff171a1e,xr,ay,az};
        v[n++] = (Vertex){0xff171a1e,xr,by,bz};
        v[n++] = (Vertex){0xff171a1e,xl,ay,az};
        v[n++] = (Vertex){0xff171a1e,xr,by,bz};
        v[n++] = (Vertex){0xff171a1e,xl,by,bz};
        v[n++] = (Vertex){0xffaeb7bd,xr,0,0};
        v[n++] = (Vertex){0xffaeb7bd,xr,ay*0.70f,az*0.70f};
        v[n++] = (Vertex){0xffaeb7bd,xr,by*0.70f,bz*0.70f};
        v[n++] = (Vertex){0xffaeb7bd,xl,0,0};
        v[n++] = (Vertex){0xffaeb7bd,xl,by*0.70f,bz*0.70f};
        v[n++] = (Vertex){0xffaeb7bd,xl,ay*0.70f,az*0.70f};
    }
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){x,y,z});
    sceGumRotateY(steer);
    sceGumRotateX(roll);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    n, NULL, v);
    sceGumPopMatrix();
}


static void init_road_texture(void) {
    int x,y;
    if(road_texture_ready) return;
    for(y=0;y<32;++y) {
        for(x=0;x<32;++x) {
            unsigned int n=(unsigned int)(x*73+y*151+x*y*17+((x^y)*31));
            int shade=34+(int)(n%18u);
            if(((x*3+y*5)%29)==0) shade-=9;
            if(((x+2*y)%37)==0) shade+=10;
            if(shade<18) shade=18;
            if(shade>66) shade=66;
            road_texture[y*32+x]=0xff000000u|((unsigned int)shade<<16)|
                                  ((unsigned int)shade<<8)|(unsigned int)shade;
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
    road_texture_ready=1;
}
static void draw_textured_road(float x,float z,float half_x,float half_z) {
    TextureVertex v[6];
    float x0=x-half_x, x1=x+half_x, z0=z-half_z, z1=z+half_z;
    float u=half_x*0.72f, w=half_z*0.72f;
    unsigned int white=0xffffffffu;
    v[0]=(TextureVertex){0.0f,0.0f,white,x0,0.008f,z0};
    v[1]=(TextureVertex){0.0f,w,white,x0,0.008f,z1};
    v[2]=(TextureVertex){u,w,white,x1,0.008f,z1};
    v[3]=(TextureVertex){0.0f,0.0f,white,x0,0.008f,z0};
    v[4]=(TextureVertex){u,w,white,x1,0.008f,z1};
    v[5]=(TextureVertex){u,0.0f,white,x1,0.008f,z0};
    sceGuTexMode(GU_PSM_8888,0,0,0);
    sceGuTexImage(0,32,32,32,road_texture);
    sceGuTexWrap(GU_REPEAT,GU_REPEAT);
    sceGuTexFilter(GU_LINEAR,GU_LINEAR);
    sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
    sceGuEnable(GU_TEXTURE_2D);
    sceGumDrawArray(GU_TRIANGLES,
        GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,
        6,NULL,v);
    sceGuDisable(GU_TEXTURE_2D);
}

static void draw_building(const Building *b) {
    float front = b->z + b->d + 0.035f;
    int row, col;
    draw_box(b->x, b->h, b->z, b->w, b->h, b->d, b->color);
    draw_box(b->x, b->h*2.0f + 0.10f, b->z, b->w + 0.16f, 0.10f,
             b->d + 0.16f, 0xff343b46);
    draw_box(b->x, b->h, front + 0.012f, b->w*0.94f, b->h*0.96f,
             0.018f, shade_color(b->color,1.12f));
    for (row = 0; row < (int)((b->h*2.0f - 1.0f)/1.35f) && row < 9; ++row) {
        for (col = -1; col <= 1; ++col) {
            float wx = b->x + col * (b->w * 0.53f);
            float wy = 1.0f + row * 1.30f;
            unsigned int glass = ((row + col + 4) % 3 == 0) ? 0xff8eb6c5 : 0xff527b91;
            if ((row + col) % 4 == 0) glass = 0xffdfb978;
            draw_box(wx,wy,front + 0.055f,0.30f,0.43f,0.035f,0xff303944);
            draw_box(wx,wy,front + 0.080f,0.245f,0.35f,0.018f,glass);
            draw_box(wx,wy - 0.25f,front + 0.085f,0.34f,0.045f,0.055f,0xffc0b7a3);
            draw_box(wx,wy + 0.02f,front + 0.102f,0.018f,0.37f,0.012f,0xffb7c1c5);
        }
    }
    draw_box(b->x,0.78f,front + 0.065f,b->w*0.30f,0.70f,0.06f,0xff252e35);
    draw_box(b->x,0.80f,front + 0.105f,b->w*0.24f,0.58f,0.025f,0xff47778b);

    /* Ground-floor retail frontage: display glass, door, canopy and striped awning. */
    if ((((int)(b->x + b->z)) % 3) == 0 && b->w > 2.5f) {
        unsigned int sign = shade_color(b->color, 0.72f);
        draw_box(b->x - b->w*0.34f,0.76f,front + 0.105f,b->w*0.30f,0.38f,0.035f,0xff25343c);
        draw_box(b->x - b->w*0.34f,0.77f,front + 0.145f,b->w*0.25f,0.30f,0.018f,0xff6c9cac);
        draw_box(b->x + b->w*0.34f,0.76f,front + 0.105f,b->w*0.30f,0.38f,0.035f,0xff25343c);
        draw_box(b->x + b->w*0.34f,0.77f,front + 0.145f,b->w*0.25f,0.30f,0.018f,0xff86aeb7);
        draw_box(b->x,1.34f,front + 0.12f,b->w*0.82f,0.16f,0.13f,sign);
        draw_box(b->x,1.35f,front + 0.20f,b->w*0.70f,0.035f,0.025f,0xffe4d5ad);
        draw_box(b->x,1.13f,front + 0.17f,b->w*0.84f,0.055f,0.18f,0xff3b5360);
        {
            int stripe;
            for (stripe=-2; stripe<=2; ++stripe) {
                draw_box(b->x + stripe*b->w*0.15f,1.12f,front + 0.28f,
                         b->w*0.075f,0.09f,0.12f,
                         (stripe%2)==0?0xffd6bd8a:0xff7b4140);
            }
        }
    }

    draw_box(b->x,1.55f,front + 0.10f,b->w*0.48f,0.10f,0.12f,0xffd5b77d);
    draw_box(b->x - b->w*0.63f, b->h, front + 0.045f,0.055f,b->h*0.90f,0.05f,0xff9b9a91);
    draw_box(b->x + b->w*0.63f, b->h, front + 0.045f,0.055f,b->h*0.90f,0.05f,0xff9b9a91);
    for (row = 0; row < (int)((b->h*2.0f - 1.2f)/1.6f) && row < 7; ++row) {
        float wy = 1.25f + row*1.55f;
        draw_box(b->x + b->w + 0.045f,wy,b->z,0.035f,0.34f,0.28f,0xff34414b);
        draw_box(b->x + b->w + 0.070f,wy,b->z,0.020f,0.27f,0.21f,0xff62899a);
    }
    draw_box(b->x - b->w*0.35f,b->h*2.0f + 0.36f,b->z,0.38f,0.22f,0.34f,0xff68717a);
    draw_box(b->x - b->w*0.35f,b->h*2.0f + 0.49f,b->z,0.25f,0.035f,0.22f,0xffa6afb4);
}

static void draw_tree(float x, float z) {
    draw_box(x,0.95f,z,0.18f,0.95f,0.18f,0xff49301d);
    draw_ellipsoid(x,2.05f,z,0.82f,0.88f,0.78f,0xff286b35);
    draw_ellipsoid(x-0.42f,2.35f,z-0.08f,0.54f,0.58f,0.52f,0xff347b3c);
    draw_ellipsoid(x+0.42f,2.28f,z+0.06f,0.52f,0.57f,0.50f,0xff398747);
    draw_ellipsoid(x,2.78f,z,0.45f,0.48f,0.44f,0xff4b9550);
    draw_box(x,0.10f,z,1.05f,0.10f,1.05f,0xff777b70);
    draw_box(x,0.19f,z,0.92f,0.035f,0.92f,0xff4d6742);
}
static void draw_civilian(float x,float z,float yaw,unsigned int jacket) {
    unsigned int pants=0xff252b35u, shoes=0xff17191du, skin=0xffbd896du;
    unsigned int hair=(jacket==0xff76533fu)?0xff3b2118u:
                      (jacket==0xff3c594du)?0xff17191bu:0xff29221fu;
    unsigned int shirt=shade_color(jacket,1.18f);
    int contact=(x==18.0f && z==18.0f);
    int female=(jacket==0xff765b78u || jacket==0xff8a4440u);
    int broad=(jacket==0xff76533fu || jacket==0xff9a6339u);
    float phase=npc_clock*1.65f+x*0.31f+z*0.19f;
    float stride=contact?0.055f:sinf(phase)*0.34f;
    float arm_swing=contact?0.06f:sinf(phase+PI)*0.30f;
    float bob=contact?fabsf(sinf(phase))*0.018f:fabsf(sinf(phase*2.0f))*0.045f;
    float drift=contact?0.0f:sinf(phase*0.32f)*0.72f;
    float side=contact?0.0f:cosf(phase*0.32f)*0.42f;
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){x+side,bob,z+drift});
    sceGumRotateY(yaw+(contact?0.0f:sinf(phase*0.32f)*0.16f));

    /* Alternating leg gait with independent knee and foot movement. */
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){-0.145f,0.70f,0.0f});
    sceGumRotateX(stride);
    draw_ellipsoid(0.0f,-0.16f,0.0f,0.145f,0.22f,0.155f,pants);
    draw_ellipsoid(0.0f,-0.43f,0.0f,0.125f,0.25f,0.135f,pants);
    draw_ellipsoid(0.0f,-0.66f,-0.07f,0.145f,0.085f,0.245f,shoes);
    sceGumPopMatrix();
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){0.145f,0.70f,0.0f});
    sceGumRotateX(-stride);
    draw_ellipsoid(0.0f,-0.16f,0.0f,0.145f,0.22f,0.155f,pants);
    draw_ellipsoid(0.0f,-0.43f,0.0f,0.125f,0.25f,0.135f,pants);
    draw_ellipsoid(0.0f,-0.66f,-0.07f,0.145f,0.085f,0.245f,shoes);
    sceGumPopMatrix();

    draw_ellipsoid(0.0f,0.88f,0.0f,female?0.235f:(broad?0.31f:0.275f),0.19f,0.19f,pants);
    draw_ellipsoid(0.0f,1.19f,0.0f,female?0.285f:(broad?0.37f:0.325f),female?0.34f:0.36f,0.205f,jacket);
    draw_ellipsoid(0.0f,1.43f,0.0f,female?0.29f:0.34f,0.17f,0.205f,shirt);
    if(female) {
        draw_ellipsoid(-0.18f,1.48f,0.015f,0.075f,0.13f,0.10f,shade_color(jacket,0.82f));
        draw_ellipsoid(0.18f,1.48f,0.015f,0.075f,0.13f,0.10f,shade_color(jacket,0.82f));
        draw_box(0.0f,0.92f,-0.18f,0.18f,0.07f,0.025f,shade_color(jacket,0.72f));
    }
    draw_ellipsoid(0.0f,1.53f,0.0f,0.105f,0.12f,0.105f,skin);
    draw_box(-0.075f,1.47f,-0.190f,0.075f,0.095f,0.025f,0xffd0d0c8);
    draw_box(0.075f,1.47f,-0.190f,0.075f,0.095f,0.025f,0xffd0d0c8);
    draw_box(0.0f,1.20f,-0.209f,0.012f,0.25f,0.012f,0xffd1c5a8);
    draw_box(-0.19f,1.18f,-0.190f,0.095f,0.095f,0.018f,shade_color(jacket,0.78f));
    draw_box(0.19f,1.18f,-0.190f,0.095f,0.095f,0.018f,shade_color(jacket,0.78f));

    /* Shoulder-to-hand chains swing opposite to the legs. */
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){-0.345f,1.37f,0.0f});
    sceGumRotateX(arm_swing);
    draw_ellipsoid(0.0f,-0.10f,0.0f,0.145f,0.205f,0.15f,jacket);
    draw_ellipsoid(-0.06f,-0.32f,-0.005f,0.105f,0.13f,0.11f,shade_color(jacket,0.88f));
    draw_ellipsoid(-0.08f,-0.51f,-0.025f,0.085f,0.19f,0.09f,jacket);
    draw_ellipsoid(-0.08f,-0.70f,-0.045f,0.085f,0.105f,0.085f,skin);
    sceGumPopMatrix();
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){0.345f,1.37f,0.0f});
    sceGumRotateX(-arm_swing);
    draw_ellipsoid(0.0f,-0.10f,0.0f,0.145f,0.205f,0.15f,jacket);
    draw_ellipsoid(0.06f,-0.32f,-0.005f,0.105f,0.13f,0.11f,shade_color(jacket,0.88f));
    draw_ellipsoid(0.08f,-0.51f,-0.025f,0.085f,0.19f,0.09f,jacket);
    draw_ellipsoid(0.08f,-0.70f,-0.045f,0.085f,0.105f,0.085f,skin);
    sceGumPopMatrix();

    /* Distinct face, ears, eyebrows, eyes, nose, mouth and hair silhouette. */
    draw_ellipsoid(0.0f,1.78f,0.0f,0.19f,0.245f,0.17f,skin);
    draw_ellipsoid(-0.19f,1.79f,-0.005f,0.045f,0.075f,0.045f,skin);
    draw_ellipsoid(0.19f,1.79f,-0.005f,0.045f,0.075f,0.045f,skin);
    draw_ellipsoid(0.0f,1.985f,0.012f,female?0.205f:0.195f,female?0.12f:0.105f,0.18f,hair);
    draw_ellipsoid(-0.155f,1.91f,-0.012f,female?0.075f:0.055f,female?0.22f:0.12f,0.145f,hair);
    draw_ellipsoid(0.155f,1.91f,-0.012f,female?0.075f:0.055f,female?0.22f:0.12f,0.145f,hair);
    if(female) {
        draw_ellipsoid(-0.19f,1.70f,0.035f,0.075f,0.22f,0.09f,hair);
        draw_ellipsoid(0.19f,1.70f,0.035f,0.075f,0.22f,0.09f,hair);
    } else {
        draw_ellipsoid(0.0f,1.63f,0.045f,0.13f,0.045f,0.12f,hair);
    }
    draw_ellipsoid(-0.072f,1.815f,-0.158f,0.030f,0.022f,0.018f,0xfff4eee0);
    draw_ellipsoid(0.072f,1.815f,-0.158f,0.030f,0.022f,0.018f,0xfff4eee0);
    draw_ellipsoid(-0.072f,1.815f,-0.174f,0.014f,0.018f,0.010f,0xff242326);
    draw_ellipsoid(0.072f,1.815f,-0.174f,0.014f,0.018f,0.010f,0xff242326);
    draw_ellipsoid(-0.072f,1.85f,-0.158f,0.042f,0.012f,0.018f,hair);
    draw_ellipsoid(0.072f,1.85f,-0.158f,0.042f,0.012f,0.018f,hair);
    draw_ellipsoid(0.0f,1.765f,-0.178f,0.028f,0.052f,0.030f,shade_color(skin,0.92f));
    draw_ellipsoid(0.0f,1.705f,-0.166f,0.052f,0.014f,0.012f,0xff70463du);
    sceGumPopMatrix();
}
static void draw_mission_marker(float x,float z) {
    draw_ellipsoid(x,0.12f,z,1.05f,0.10f,1.05f,0xffb87b28);
    draw_box(x,1.55f,z,0.10f,1.35f,0.10f,0xffd69a35);
    draw_ellipsoid(x,2.95f,z,0.42f,0.42f,0.42f,0xffffd45c);
}
static void draw_lamp(float x, float z) {
    draw_box(x,2.05f,z,0.075f,2.05f,0.075f,0xff35383b);
    draw_box(x+0.25f,4.05f,z,0.34f,0.055f,0.055f,0xff35383b);
    draw_box(x+0.53f,3.91f,z,0.07f,0.19f,0.07f,0xff35383b);
    draw_ellipsoid(x+0.53f,3.77f,z,0.22f,0.10f,0.19f,0xffffe6a5);
}
static void draw_bench(float x, float z) {
    draw_box(x,0.55f,z,0.76f,0.08f,0.25f,0xff795338);
    draw_box(x,0.88f,z+0.20f,0.76f,0.32f,0.07f,0xff795338);
    draw_box(x-0.58f,0.32f,z,0.06f,0.28f,0.07f,0xff343b40);
    draw_box(x+0.58f,0.32f,z,0.06f,0.28f,0.07f,0xff343b40);
    draw_box(x,0.32f,z-0.08f,0.06f,0.28f,0.06f,0xff343b40);
    draw_box(x,0.32f,z+0.08f,0.06f,0.28f,0.06f,0xff343b40);
}
static void draw_traffic_light(float x, float z, int facing) {
    float side = facing ? 0.0f : 1.0f;
    draw_box(x,1.75f,z,0.055f,1.75f,0.055f,0xff34383c);
    draw_box(x,3.18f,z,0.19f,0.43f,0.15f,0xff22282d);
    draw_ellipsoid(x,3.42f,z-0.16f*side,0.085f,0.085f,0.07f,0xffe34b38);
    draw_ellipsoid(x,3.18f,z-0.16f*side,0.085f,0.085f,0.07f,0xffffd35b);
    draw_ellipsoid(x,2.94f,z-0.16f*side,0.085f,0.085f,0.07f,0xff56b96c);
}
static void draw_crosswalk(void) {
    int i;
    for (i=-4;i<=4;++i) {
        draw_box(i*0.62f,0.035f,-4.12f,0.20f,0.018f,0.72f,0xffe9e8db);
        draw_box(i*0.62f,0.035f, 4.12f,0.20f,0.018f,0.72f,0xffe9e8db);
        draw_box(-4.12f,0.035f,i*0.62f,0.72f,0.018f,0.20f,0xffe9e8db);
        draw_box( 4.12f,0.035f,i*0.62f,0.72f,0.018f,0.20f,0xffe9e8db);
    }
}
static void draw_street_scene(void) {
    int i;
    for (i=-6;i<=6;++i) {
        draw_box(i*5.0f,0.018f,0,1.35f,0.018f,0.075f,0xffd7d4c8);
        draw_box(0,0.018f,i*5.0f,0.075f,0.018f,1.35f,0xffd7d4c8);
    }
    draw_box(0,0.022f,-4.35f,65.0f,0.018f,0.045f,0xffd1d0c4);
    draw_box(0,0.022f, 4.35f,65.0f,0.018f,0.045f,0xffd1d0c4);
    draw_box(-4.35f,0.022f,0,0.045f,0.018f,65.0f,0xffd1d0c4);
    draw_box( 4.35f,0.022f,0,0.045f,0.018f,65.0f,0xffd1d0c4);
    draw_crosswalk();
    for (i=-7;i<=7;++i) {
        draw_box(i*4.0f,0.035f,6.25f,0.025f,0.012f,0.88f,0xff777d7b);
        draw_box(i*4.0f,0.035f,-6.25f,0.025f,0.012f,0.88f,0xff777d7b);
        draw_box(6.25f,0.035f,i*4.0f,0.88f,0.012f,0.025f,0xff777d7b);
        draw_box(-6.25f,0.035f,i*4.0f,0.88f,0.012f,0.025f,0xff777d7b);
    }
    draw_box(-3.75f,0.04f,-2.5f,0.23f,0.014f,0.42f,0xff262b30);
    draw_box( 3.75f,0.04f, 2.5f,0.23f,0.014f,0.42f,0xff262b30);
    for (i=-3;i<=3;++i) {
        draw_box(-3.75f+i*0.06f,0.058f,-2.5f,0.012f,0.008f,0.36f,0xff899094);
        draw_box( 3.75f+i*0.06f,0.058f, 2.5f,0.012f,0.008f,0.36f,0xff899094);
    }
}


/* Distant skyline silhouettes prevent the playable district from ending at a bare horizon. */
static void draw_city_skyline(void) {
    static const float x[10]={-82.0f,-65.0f,-48.0f,-30.0f,-9.0f,14.0f,34.0f,53.0f,70.0f,86.0f};
    static const float h[10]={13.0f,18.0f,12.0f,23.0f,16.0f,20.0f,14.0f,25.0f,17.0f,12.0f};
    static const unsigned int col[10]={
        0xff59616b,0xff626b75,0xff596775,0xff4e5b69,0xff5c6570,
        0xff566574,0xff62636a,0xff53616d,0xff626b73,0xff59616b
    };
    int i;
    for(i=0;i<10;++i) {
        float w=3.8f+(float)(i%3)*1.1f;
        float d=4.0f+(float)(i%2)*1.4f;
        draw_box(x[i],h[i],-78.0f,w,h[i],d,col[i]);
        draw_box(x[i],h[i]*2.0f+0.45f,-78.0f,w*0.72f,0.45f,d*0.72f,0xff626f79);
        draw_box(x[i],h[i]*2.0f+1.05f,-78.0f,w*0.24f,0.15f,d*0.24f,0xff87919a);
        draw_box(x[i],h[i],78.0f,w,h[i],d,shade_color(col[i],0.92f));
    }
    for(i=0;i<7;++i) {
        float z=-62.0f+(float)i*20.0f;
        draw_box(-84.0f,10.0f+(float)(i%3)*3.0f,z,4.5f,10.0f+(float)(i%3)*3.0f,4.8f,0xff596672);
        draw_box(84.0f,12.0f+(float)(i%2)*5.0f,z,5.0f,12.0f+(float)(i%2)*5.0f,4.5f,0xff53616d);
    }
}

static void draw_player(void) {
    float swing = sinf(walk_phase) * 0.42f;
    float step = fabsf(sinf(walk_phase)) * 0.045f;
    sceGumPushMatrix();
    {
        sceGumTranslate(&(ScePspFVector3){player_x,0.0f,player_z});
        sceGumRotateY(player_yaw);
        draw_ellipsoid(0,1.43f,0,0.15f,0.19f,0.14f,0xffbb8567);
        draw_ellipsoid(0,1.08f,0,0.35f,0.47f,0.22f,0xff263f72);
        draw_ellipsoid(0,0.79f,0,0.31f,0.19f,0.20f,0xff243961);
        /* Jacket tailoring, raised collar, zipper and pocket stitching. */
        draw_box(0,1.42f,-0.035f,0.29f,0.10f,0.205f,0xff1c3156);
        draw_box(-0.105f,1.20f,-0.225f,0.095f,0.18f,0.018f,0xff304f82);
        draw_box(0.105f,1.20f,-0.225f,0.095f,0.18f,0.018f,0xff304f82);
        draw_box(0,1.12f,-0.238f,0.018f,0.31f,0.014f,0xffc4cbd0);
        draw_box(-0.20f,0.98f,-0.222f,0.12f,0.025f,0.018f,0xff8b9bb0);
        draw_box(0.20f,0.98f,-0.222f,0.12f,0.025f,0.018f,0xff8b9bb0);
        draw_box(0,0.78f,-0.19f,0.29f,0.045f,0.035f,0xff35343a);
        draw_box(-0.22f,1.18f,-0.15f,0.035f,0.16f,0.025f,0xff71839b);
        draw_box(0.22f,1.18f,-0.15f,0.035f,0.16f,0.025f,0xff71839b);

        draw_ellipsoid(0,1.83f,0,0.225f,0.30f,0.19f,0xffc99470);
        draw_ellipsoid(0,2.045f,0.018f,0.232f,0.115f,0.205f,0xff30251f);
        draw_ellipsoid(-0.17f,1.99f,0.025f,0.07f,0.15f,0.15f,0xff30251f);
        draw_ellipsoid(0.17f,1.99f,0.025f,0.07f,0.15f,0.15f,0xff30251f);
        draw_ellipsoid(-0.23f,1.84f,0,0.055f,0.085f,0.065f,0xffbd896d);
        draw_ellipsoid(0.23f,1.84f,0,0.055f,0.085f,0.065f,0xffbd896d);
        draw_ellipsoid(-0.078f,1.865f,-0.174f,0.033f,0.026f,0.018f,0xfff4e8d3);
        draw_ellipsoid(0.078f,1.865f,-0.174f,0.033f,0.026f,0.018f,0xfff4e8d3);
        draw_ellipsoid(-0.078f,1.865f,-0.190f,0.014f,0.019f,0.010f,0xff252326);
        draw_ellipsoid(0.078f,1.865f,-0.190f,0.014f,0.019f,0.010f,0xff252326);
        draw_ellipsoid(-0.078f,1.91f,-0.18f,0.043f,0.015f,0.018f,0xff47352e);
        draw_ellipsoid(0.078f,1.91f,-0.18f,0.043f,0.015f,0.018f,0xff47352e);
        draw_ellipsoid(0,1.78f,-0.195f,0.035f,0.055f,0.035f,0xffb98263);
        draw_ellipsoid(0,1.69f,-0.178f,0.060f,0.018f,0.016f,0xff754c43);

        sceGumPushMatrix();
        sceGumTranslate(&(ScePspFVector3){-0.34f,1.38f,0});
        sceGumRotateX(swing);
        draw_ellipsoid(0,-0.20f,0,0.145f,0.23f,0.15f,0xff263f72);
        draw_ellipsoid(0,-0.42f,-0.015f,0.105f,0.15f,0.11f,0xff263f72);
        draw_ellipsoid(0,-0.55f,-0.015f,0.105f,0.10f,0.105f,0xffbd896d);
        draw_ellipsoid(0,-0.70f,-0.025f,0.095f,0.13f,0.095f,0xffbd896d);
        sceGumPopMatrix();

        sceGumPushMatrix();
        sceGumTranslate(&(ScePspFVector3){0.34f,1.38f,0});
        sceGumRotateX(-swing);
        draw_ellipsoid(0,-0.20f,0,0.135f,0.25f,0.14f,0xff263f72);
        draw_ellipsoid(0,-0.43f,0,0.115f,0.12f,0.12f,0xffbd896d);
        draw_ellipsoid(0,-0.60f,-0.015f,0.105f,0.22f,0.105f,0xff263f72);
        draw_ellipsoid(0,-0.79f,-0.045f,0.085f,0.105f,0.085f,0xffc99470);
        sceGumPopMatrix();

        sceGumPushMatrix();
        sceGumTranslate(&(ScePspFVector3){-0.17f,0.70f,0});
        sceGumRotateX(-swing);
        draw_ellipsoid(0,-0.19f,0,0.145f,0.24f,0.15f,0xff252a32);
        draw_ellipsoid(0,-0.40f,0,0.12f,0.12f,0.12f,0xff30343b);
        draw_ellipsoid(0,-0.53f,0,0.115f,0.19f,0.12f,0xff252a32);
        draw_box(0,-0.38f,-0.115f,0.075f,0.018f,0.012f,0xff555b62);
        draw_ellipsoid(0,-0.64f,-0.06f+step,0.15f,0.07f,0.25f,0xff17191d);
        draw_box(0,-0.64f,-0.12f+step,0.13f,0.025f,0.11f,0xff777d83);
        sceGumPopMatrix();

        sceGumPushMatrix();
        sceGumTranslate(&(ScePspFVector3){0.17f,0.70f,0});
        sceGumRotateX(swing);
        draw_ellipsoid(0,-0.19f,0,0.155f,0.25f,0.16f,0xff252a32);
        draw_ellipsoid(0,-0.40f,0,0.13f,0.13f,0.13f,0xff30343b);
        draw_ellipsoid(0,-0.52f,0,0.125f,0.20f,0.13f,0xff252a32);
        draw_ellipsoid(0,-0.64f,-0.06f+step,0.15f,0.07f,0.25f,0xff17191d);
        draw_box(0,-0.64f,-0.12f+step,0.13f,0.025f,0.11f,0xff555b62);
        sceGumPopMatrix();
    }
    sceGumPopMatrix();
}

static void draw_car(void) {
    sceGumPushMatrix();
    {
        ScePspFVector3 p = {car_x,0.0f,car_z};
        sceGumTranslate(&p);
        sceGumRotateY(car_yaw);

        /* Low sports-sedan body and sculpted hood / trunk */
        draw_car_hull();
        draw_box(-0.91f,0.66f,0,0.12f,0.20f,1.30f,0xff6d1821);
        draw_box(0.91f,0.66f,0,0.12f,0.20f,1.30f,0xff6d1821);
        draw_box(0,1.02f,-1.02f,0.91f,0.16f,0.62f,0xffa52b32);
        draw_box(0,0.98f,1.30f,0.92f,0.15f,0.40f,0xff741b24);
        draw_car_cabin_mesh();
        /* Sport trim: wheel arches, rocker panels, mirrors and bonnet creases. */
        draw_box(-0.99f,0.48f,0,0.075f,0.12f,1.34f,0xff252a30);
        draw_box(0.99f,0.48f,0,0.075f,0.12f,1.34f,0xff252a30);
        draw_box(-0.48f,1.035f,-1.10f,0.018f,0.012f,0.42f,0xffc85b58);
        draw_box(0.48f,1.035f,-1.10f,0.018f,0.012f,0.42f,0xffc85b58);
        draw_box(-0.88f,1.43f,-0.18f,0.16f,0.10f,0.12f,0xff8d2028);
        draw_box(0.88f,1.43f,-0.18f,0.16f,0.10f,0.12f,0xff8d2028);
        draw_box(-0.91f,1.48f,-0.18f,0.13f,0.055f,0.10f,0xff20262b);
        draw_box(0.91f,1.48f,-0.18f,0.13f,0.055f,0.10f,0xff20262b);

        /* Windscreens and side windows */
        draw_box(0,1.34f,-0.39f,0.69f,0.27f,0.035f,0xff78aabd);
        draw_box(0,1.34f,0.65f,0.69f,0.27f,0.035f,0xff78aabd);
        draw_box(-0.795f,1.36f,0.12f,0.035f,0.24f,0.37f,0xff78aabd);
        draw_box(0.795f,1.36f,0.12f,0.035f,0.24f,0.37f,0xff78aabd);
        /* Dark window pillars and subtle door handles / panel gaps. */
        draw_box(-0.78f,1.34f,0.12f,0.045f,0.29f,0.045f,0xff252b32);
        draw_box(0.78f,1.34f,0.12f,0.045f,0.29f,0.045f,0xff252b32);
        draw_box(-0.925f,0.91f,0.22f,0.035f,0.025f,0.20f,0xffd2a0a0);
        draw_box(0.925f,0.91f,0.22f,0.035f,0.025f,0.20f,0xffd2a0a0);
        draw_box(-0.94f,0.72f,-0.05f,0.025f,0.012f,0.55f,0xffc24a4b);
        draw_box(0.94f,0.72f,-0.05f,0.025f,0.012f,0.55f,0xffc24a4b);

        /* Front grille, headlights, rear lights and bumpers */
        draw_box(0,0.66f,-1.755f,0.42f,0.12f,0.035f,0xff20262b);
        draw_box(-0.68f,0.82f,-1.76f,0.20f,0.10f,0.045f,0xffffe5a0);
        draw_box(0.68f,0.82f,-1.76f,0.20f,0.10f,0.045f,0xffffe5a0);
        draw_box(-0.70f,0.80f,1.73f,0.17f,0.11f,0.045f,0xffd52a20);
        draw_box(0.70f,0.80f,1.73f,0.17f,0.11f,0.045f,0xffd52a20);
        draw_box(0,0.43f,-1.77f,0.98f,0.10f,0.10f,0xff34383d);
        draw_box(0,0.43f,1.77f,0.98f,0.10f,0.10f,0xff34383d);

        /* Four round tyres with metallic hubs */
        draw_wheel(-1.02f,0.43f,-1.05f,car_steer,wheel_roll);
        draw_wheel( 1.02f,0.43f,-1.05f,car_steer,wheel_roll);
        draw_wheel(-1.02f,0.43f, 1.05f,0.0f,wheel_roll);
        draw_wheel( 1.02f,0.43f, 1.05f,0.0f,wheel_roll);
    }
    sceGumPopMatrix();
}


/* Moving civilian traffic gives the avenues scale and life. */
static void draw_traffic_car(float x,float z,float yaw,unsigned int paint) {
    sceGumPushMatrix();
    sceGumTranslate(&(ScePspFVector3){x,0.0f,z});
    sceGumRotateY(yaw);
    draw_box(0.0f,0.62f,0.0f,0.86f,0.27f,1.62f,paint);
    draw_box(0.0f,0.82f,-1.20f,0.79f,0.13f,0.38f,shade_color(paint,0.86f));
    draw_box(0.0f,0.82f,1.20f,0.79f,0.13f,0.38f,shade_color(paint,0.76f));
    draw_box(0.0f,0.98f,-0.22f,0.64f,0.34f,0.76f,shade_color(paint,0.88f));
    draw_box(0.0f,1.01f,-0.60f,0.57f,0.22f,0.025f,0xff6f9dad);
    draw_box(0.0f,1.01f,0.18f,0.57f,0.22f,0.025f,0xff638b9b);
    draw_box(-0.655f,1.00f,-0.20f,0.025f,0.21f,0.31f,0xff6f9dad);
    draw_box(0.655f,1.00f,-0.20f,0.025f,0.21f,0.31f,0xff6f9dad);
    draw_box(-0.87f,0.92f,-0.30f,0.035f,0.045f,0.16f,0xff242b31);
    draw_box(0.87f,0.92f,-0.30f,0.035f,0.045f,0.16f,0xff242b31);
    draw_box(-0.63f,0.73f,-1.61f,0.17f,0.075f,0.035f,0xffffe7b0);
    draw_box(0.63f,0.73f,-1.61f,0.17f,0.075f,0.035f,0xffffe7b0);
    draw_box(-0.63f,0.72f,1.61f,0.16f,0.075f,0.035f,0xffd23b32);
    draw_box(0.63f,0.72f,1.61f,0.16f,0.075f,0.035f,0xffd23b32);
    draw_box(0.0f,0.39f,-1.64f,0.80f,0.09f,0.09f,0xff343a40);
    draw_box(0.0f,0.39f,1.64f,0.80f,0.09f,0.09f,0xff343a40);
    draw_wheel(-0.88f,0.40f,-1.02f,0.0f,0.0f);
    draw_wheel(0.88f,0.40f,-1.02f,0.0f,0.0f);
    draw_wheel(-0.88f,0.40f,1.02f,0.0f,0.0f);
    draw_wheel(0.88f,0.40f,1.02f,0.0f,0.0f);
    sceGumPopMatrix();
}

static void setup_gu(void) {
    init_road_texture();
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
    /* Compact downtown blocks: buildings sit between a connected street grid. */
    static const Building buildings[] = {
        {-12,-12,3.6f,5.0f,3.7f,0xff59616d},
        { 12,-12,3.8f,7.0f,3.6f,0xff765b4d},
        {-28,-12,3.4f,4.2f,3.8f,0xff526b78},
        { 28,-12,3.5f,6.0f,3.7f,0xff78634f},
        {-12, 12,3.7f,5.8f,3.6f,0xff665d70},
        { 12, 12,3.5f,4.8f,3.8f,0xff52685b},
        {-28, 12,3.5f,6.2f,3.7f,0xff6e6254},
        { 28, 12,3.8f,5.0f,3.6f,0xff596778},
        {-12,-28,3.8f,7.2f,3.6f,0xff735b57},
        { 12,-28,3.6f,5.5f,3.8f,0xff53616d},
        {-28,-28,3.5f,4.6f,3.6f,0xff765e49},
        { 28,-28,3.7f,6.4f,3.8f,0xff536b65},
        {-12, 28,3.6f,5.2f,3.7f,0xff6a596e},
        { 12, 28,3.8f,7.5f,3.6f,0xff536477},
        {-28, 28,3.5f,4.8f,3.8f,0xff78634f},
        { 28, 28,3.7f,6.0f,3.6f,0xff5b6d5c},
        /* Secondary buildings fill the blocks and give the district a real skyline. */
        {-7,-7,2.2f,3.6f,2.8f,0xff806b58},
        { 7,-7,2.0f,4.1f,2.7f,0xff596d78},
        {-33,-7,2.1f,3.5f,2.9f,0xff79645a},
        { 33,-7,2.3f,3.8f,2.8f,0xff596b60},
        {-7, 7,2.1f,3.7f,2.8f,0xff5a6878},
        { 7, 7,2.2f,3.6f,2.9f,0xff80604f},
        {-33, 7,2.0f,3.8f,2.8f,0xff586d67},
        { 33, 7,2.2f,3.5f,2.9f,0xff756579},
        {-7,-33,2.1f,3.8f,2.8f,0xff586b7b},
        { 7,-33,2.2f,3.5f,2.9f,0xff80624e},
        {-33,-33,2.0f,3.7f,2.8f,0xff5d7163},
        { 33,-33,2.1f,3.8f,2.9f,0xff79645a},
        {-7, 33,2.2f,3.5f,2.8f,0xff586a7b},
        { 7, 33,2.0f,3.8f,2.9f,0xff7b6252}
    };
    int i;
    unsigned int old_buttons = 0;
    SceCtrlData pad;
    pspDebugScreenInit();
    setup_gu();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    for (;;) {
        float distance;
        int moving = 0;
        sceCtrlReadBufferPositive(&pad,1);
        npc_clock += 0.016f;
        traffic_x += 0.052f;
        traffic_z -= 0.047f;
        if (traffic_x > 31.0f) traffic_x = -31.0f;
        if (traffic_z < -31.0f) traffic_z = 31.0f;
        distance = sqrtf((player_x-car_x)*(player_x-car_x) +
                         (player_z-car_z)*(player_z-car_z));

        /* Triangle is edge-triggered so holding it cannot rapidly enter/exit. */
        if ((pad.Buttons & PSP_CTRL_TRIANGLE) && !(old_buttons & PSP_CTRL_TRIANGLE)) {
            if (!driving && distance < 3.0f) {
                driving = 1;
                car_speed = 0.0f;
            } else if (driving) {
                driving = 0;
                player_x = car_x + cosf(car_yaw) * 1.8f;
                player_z = car_z + sinf(car_yaw) * 1.8f;
                player_yaw = car_yaw;
                car_speed = 0.0f;
            }
        }
        old_buttons = pad.Buttons;

        if (driving) {
            float old_x = car_x, old_z = car_z;
            float steer_target = 0.0f;
            float analog_x = ((float)pad.Lx - 128.0f) / 128.0f;
            if (analog_x > 0.16f || analog_x < -0.16f) steer_target = analog_x * 0.58f;
            if (pad.Buttons & PSP_CTRL_LEFT) steer_target = -0.48f;
            if (pad.Buttons & PSP_CTRL_RIGHT) steer_target = 0.48f;
            car_steer += (steer_target - car_steer) * 0.16f;

            if (pad.Buttons & PSP_CTRL_UP) {
                car_speed += (car_speed < 0.0f ? 0.020f : 0.009f);
                if (car_speed > 0.42f) car_speed = 0.42f;
            } else if (pad.Buttons & PSP_CTRL_DOWN) {
                if (car_speed > 0.025f) car_speed -= 0.026f;
                else {
                    car_speed -= 0.006f;
                    if (car_speed < -0.19f) car_speed = -0.19f;
                }
            } else {
                car_speed *= 0.985f;
                if (fabsf(car_speed) < 0.002f) car_speed = 0.0f;
            }

            /* Steering response grows with speed; the car has inertia. */
            car_yaw += car_steer * car_speed * 0.19f;
            car_x += sinf(car_yaw) * car_speed;
            car_z -= cosf(car_yaw) * car_speed;
            wheel_roll += car_speed * 0.75f;

            /* Keep the vehicle inside the test district. */
            if (car_x < -31.0f || car_x > 31.0f || car_z < -31.0f || car_z > 31.0f) {
                car_x = old_x; car_z = old_z; car_speed *= -0.18f;
            }
            /* Basic solid-building collision boxes. */
            for (i = 0; i < (int)(sizeof(buildings)/sizeof(buildings[0])); ++i) {
                const Building *b = &buildings[i];
                if (fabsf(car_x-b->x) < b->w+1.15f && fabsf(car_z-b->z) < b->d+1.85f) {
                    car_x = old_x; car_z = old_z; car_speed *= -0.22f;
                    break;
                }
            }
            /* Traffic vehicles are solid: impacts stop and bounce the player's car. */
            if ((fabsf(car_x-traffic_x) < 2.25f && fabsf(car_z) < 3.55f) ||
                (fabsf(car_x) < 2.25f && fabsf(car_z-traffic_z) < 3.55f)) {
                car_x = old_x; car_z = old_z; car_speed *= -0.30f;
            }
            if (fabsf(car_speed) < 0.025f) car_pitch = 0.0f;
            else car_pitch = (pad.Buttons & PSP_CTRL_UP) ? -0.025f : 0.018f;
        } else {
            float analog_x=((float)pad.Lx-128.0f)/128.0f;
            float analog_y=((float)pad.Ly-128.0f)/128.0f;
            float forward=0.0f, old_x=player_x, old_z=player_z;
            if(analog_x>0.16f||analog_x< -0.16f) player_yaw+=analog_x*0.052f;
            if(pad.Buttons&PSP_CTRL_LEFT) player_yaw-=0.045f;
            if(pad.Buttons&PSP_CTRL_RIGHT) player_yaw+=0.045f;
            if(analog_y< -0.18f) forward=1.0f;
            if(analog_y>0.18f) forward=-1.0f;
            if(pad.Buttons&PSP_CTRL_UP) forward=1.0f;
            if(pad.Buttons&PSP_CTRL_DOWN) forward=-1.0f;
            if(forward!=0.0f) {
                float move=0.105f*forward;
                player_x+=sinf(player_yaw)*move;
                player_z-=cosf(player_yaw)*move;
                moving=1;
            }
            if(moving) walk_phase+=0.22f;
            if(player_x< -31.0f) player_x=-31.0f;
            if(player_x>31.0f) player_x=31.0f;
            if(player_z< -31.0f) player_z=-31.0f;
            if(player_z>31.0f) player_z=31.0f;
            for(i=0;i<(int)(sizeof(buildings)/sizeof(buildings[0]));++i) {
                const Building *b=&buildings[i];
                if(fabsf(player_x-b->x)<b->w+0.42f && fabsf(player_z-b->z)<b->d+0.42f) {
                    player_x=old_x; player_z=old_z; break;
                }
            }
            /* Pedestrians cannot walk through the moving traffic cars. */
            if ((fabsf(player_x-traffic_x) < 1.35f && fabsf(player_z) < 2.35f) ||
                (fabsf(player_x) < 1.35f && fabsf(player_z-traffic_z) < 2.35f)) {
                player_x=old_x; player_z=old_z;
            }
        }

        sceGuStart(GU_DIRECT,display_list);
        sceGuClearColor(0xffb8d7ef);
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(55.0f + (driving ? fabsf(car_speed)*9.0f : 0.0f),16.0f/9.0f,0.5f,250.0f);
        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        {
            float cx=driving?car_x:player_x, cz=driving?car_z:player_z;
            float yaw=driving?car_yaw:player_yaw, look=driving?car_speed:0.0f;
            float dist=driving?(7.4f+fabsf(car_speed)*1.8f):5.8f;
            float dx=cx-sinf(yaw)*dist, dy=driving?(3.35f+fabsf(car_speed)*0.55f):3.25f;
            float dz=cz+cosf(yaw)*dist;
            float tx=cx+sinf(yaw)*look*2.0f, ty=driving?1.0f:1.45f, tz=cz-cosf(yaw)*look*2.0f;
            ScePspFVector3 eye,target,up={0.0f,1.0f,0.0f};
            if(!camera_ready) {
                camera_x=dx; camera_y=dy; camera_z=dz;
                camera_tx=tx; camera_ty=ty; camera_tz=tz; camera_ready=1;
            } else {
                float follow=driving?0.13f:0.18f;
                camera_x+=(dx-camera_x)*follow; camera_y+=(dy-camera_y)*follow;
                camera_z+=(dz-camera_z)*follow;
                camera_tx+=(tx-camera_tx)*0.20f; camera_ty+=(ty-camera_ty)*0.20f;
                camera_tz+=(tz-camera_tz)*0.20f;
            }
            eye.x=camera_x; eye.y=camera_y; eye.z=camera_z;
            target.x=camera_tx; target.y=camera_ty; target.z=camera_tz;
            sceGumLookAt(&eye,&target,&up);
        }
        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        /* Bright, layered city district: landscaped blocks, asphalt, curbs and pavements. */
        draw_box(0,-0.35f,0,180.0f,0.25f,180.0f,0xff596b50);
        /* Sidewalk plazas and darker asphalt shoulders break up the flat ground. */
        draw_box(0,-0.045f,-12.0f,70.0f,0.045f,1.15f,0xff777d7b);
        draw_box(0,-0.045f,12.0f,70.0f,0.045f,1.15f,0xff777d7b);
        draw_box(-12.0f,-0.045f,0,1.15f,0.045f,70.0f,0xff777d7b);
        draw_box(12.0f,-0.045f,0,1.15f,0.045f,70.0f,0xff777d7b);
        /* Three connected asphalt avenues in each direction, with raised sidewalks. */
        for (i=-1;i<=1;++i) {
            float lane = (float)i * 20.0f;
            draw_box(0,-0.08f,lane,70.0f,0.08f,4.4f,0xff292f35);
            draw_box(lane,-0.08f,0,4.4f,0.08f,70.0f,0xff292f35);
            draw_textured_road(0.0f,lane,70.0f,4.4f);
            draw_textured_road(lane,0.0f,4.4f,70.0f);
            draw_box(0,0.015f,lane+5.25f,70.0f,0.095f,0.82f,0xff92938f);
            draw_box(0,0.015f,lane-5.25f,70.0f,0.095f,0.82f,0xff92938f);
            draw_box(lane+5.25f,0.015f,0,0.82f,0.095f,70.0f,0xff92938f);
            draw_box(lane-5.25f,0.015f,0,0.82f,0.095f,70.0f,0xff92938f);
            draw_box(0,0.075f,lane+6.12f,70.0f,0.045f,0.10f,0xffc4c2b7);
            draw_box(0,0.075f,lane-6.12f,70.0f,0.045f,0.10f,0xffc4c2b7);
            draw_box(lane+6.12f,0.075f,0,0.10f,0.045f,70.0f,0xffc4c2b7);
            draw_box(lane-6.12f,0.075f,0,0.10f,0.045f,70.0f,0xffc4c2b7);
            /* Broken centre lines: short, repeated road paint instead of long bars. */
            {
                int mark;
                for (mark=-6;mark<=6;++mark) {
                    draw_box(mark*5.0f,0.012f,lane,1.25f,0.012f,0.055f,0xffd7d4c8);
                    draw_box(lane,0.012f,mark*5.0f,0.055f,0.012f,1.25f,0xffd7d4c8);
                }
            }
        }
        /* Small grass verges and landscaped city corners */
        draw_box(-9.0f,0.01f,-9.0f,1.0f,0.025f,1.0f,0xff78935d);
        draw_box(9.0f,0.01f,-9.0f,1.0f,0.025f,1.0f,0xff78935d);
        draw_box(-9.0f,0.01f,9.0f,1.0f,0.025f,1.0f,0xff78935d);
        draw_box(9.0f,0.01f,9.0f,1.0f,0.025f,1.0f,0xff78935d);
        draw_street_scene();
        draw_city_skyline();

        for (i = 0; i < (int)(sizeof(buildings)/sizeof(buildings[0])); ++i)
            draw_building(&buildings[i]);

        draw_tree(-8,-10); draw_tree(8,-10);
        draw_tree(-31,-18); draw_tree(31,18);
        draw_tree(-31,18); draw_tree(31,-18);
        draw_tree(-18,-10); draw_tree(18,-10);
        draw_tree(-8,10); draw_tree(8,10);
        draw_tree(-18,10); draw_tree(18,10);
        draw_tree(-24,-10); draw_tree(24,-10);
        draw_tree(-24,10); draw_tree(24,10);
        draw_lamp(-7,-7); draw_lamp(7,-7);
        draw_lamp(-27,-7); draw_lamp(27,7);
        draw_lamp(-7,7); draw_lamp(7,7);
        draw_lamp(-27,7); draw_lamp(27,-7);
        draw_bench(-9.2f,-7.0f); draw_bench(9.2f,7.0f);
        draw_bench(-29.0f,8.0f); draw_bench(29.0f,-8.0f);
        draw_traffic_light(-4.75f,-4.75f,0);
        draw_traffic_light(4.75f,4.75f,1);
        if(story_stage==1) draw_mission_marker(18.0f,18.0f);
        if(story_stage==2) draw_mission_marker(18.0f,18.0f);
        /* Street population: individually placed people with varied outfits. */
        draw_civilian(-9.0f,13.0f,0.4f,0xff526c83);
        draw_civilian(24.0f,-13.0f,-1.1f,0xff76533f);
        draw_civilian(18.0f,18.0f,2.7f,0xff3c594d);
        draw_civilian(-16.0f,8.0f,1.2f,0xff765b78);
        draw_civilian(14.0f,-8.0f,-0.5f,0xff9a6339);
        draw_civilian(-23.0f,-17.0f,2.0f,0xff3e6570);
        draw_civilian(27.0f,18.0f,-2.4f,0xff6d7045);
        draw_civilian(-17.0f,25.0f,0.8f,0xff8a4440);

        /* Soft ground contact shadows help both models sit naturally in the scene. */
        draw_ellipsoid(car_x,0.018f,car_z,1.38f,0.025f,1.92f,0xff343b35);
        if (!driving) {
            draw_ellipsoid(player_x,0.018f,player_z,0.44f,0.022f,0.32f,0xff3d5038);
        }
        draw_ellipsoid(traffic_x,0.018f,0.0f,1.16f,0.024f,1.92f,0xff343b35);
        draw_ellipsoid(0.0f,0.018f,traffic_z,1.16f,0.024f,1.92f,0xff343b35);
        draw_traffic_car(traffic_x,0.0f,-PI*0.5f,0xff344f72);
        draw_traffic_car(0.0f,traffic_z,0.0f,0xffb8b9b4);
        draw_car();
        if (!driving) draw_player();

        sceGuFinish();
        sceGuSync(0,0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();

        if(story_stage==0 && driving) story_stage=1;
        if(story_stage==1 && driving &&
           sqrtf((car_x-18.0f)*(car_x-18.0f)+(car_z-18.0f)*(car_z-18.0f))<4.0f) {
            story_stage=2; car_speed=0.0f;
        }
        if(story_stage==2 && !driving && sqrtf((player_x-18.0f)*(player_x-18.0f)+(player_z-18.0f)*(player_z-18.0f))<3.0f) story_stage=3;
        pspDebugScreenSetXY(1,1);
        pspDebugScreenSetTextColor(0xffffffff);
        pspDebugScreenPrintf("NEXTCRIME  |  STORY MODE\n");
        if(story_stage==0) {
            pspDebugScreenPrintf("MISSION 01: THE FIRST RIDE\n");
            pspDebugScreenPrintf("Find your red car. Press TRIANGLE.\n");
        } else if(story_stage==1) {
            pspDebugScreenPrintf("MISSION 01: REACH THE SAFEHOUSE\n");
            pspDebugScreenPrintf("Follow the gold marker.\n");
        } else if(story_stage==2) {
            pspDebugScreenPrintf("MISSION 02: MEET THE CONTACT\n");
            pspDebugScreenPrintf("Park, get out and meet Murat.\n");
        } else {
            pspDebugScreenPrintf("MISSION COMPLETE\n");
            pspDebugScreenPrintf("Murat: You are late. We need to talk.\n");
        }
        if(driving) pspDebugScreenPrintf("DRIVE: ANALOG / D-PAD | TRIANGLE: EXIT\n");
        else pspDebugScreenPrintf("MOVE: ANALOG / D-PAD | TRIANGLE: ENTER\n");
        pspDebugScreenPrintf("Build 1.3 - city detail, character variety & animation");
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
