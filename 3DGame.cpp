// ============================================================
//  3D Brick Breaker  –  "Room View"
//  Camera looks INTO a room from outside the door.
//  Paddle  = at the door entrance (front Z), moves UP/DOWN/LEFT/RIGHT
//  Bricks  = plastered on the far wall (back Z), 3 depth layers
//  Ball    = bounces in all 6 directions inside the room
//
//  Controls:
//    A / D  or  LEFT / RIGHT  arrow  – paddle horizontal
//    W / S  or  UP   / DOWN   arrow  – paddle vertical
//    R  – restart     ESC – quit
//    Left-click – start
//
//  Compile:
//    g++ 3DGame.cpp -lGL -lGLU -lglut -o game3d && ./game3d
// ============================================================

#include <GL/glut.h>
#include <cmath>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <ctime>

// ------------------------------------------------------------------
// Window
// ------------------------------------------------------------------
static int WIN_W = 1920;
static int WIN_H = 1080;

// ------------------------------------------------------------------
// Room dimensions  (all in world units)
//   X:  -320 .. +320   (left–right)
//   Y:  -220 .. +220   (floor–ceiling)
//   Z:  -420 .. +360   (far wall … door/front)
// ------------------------------------------------------------------
static const float RX  = 320.0f;   // half room width
static const float RY  = 220.0f;   // half room height
static const float Z_FAR  = -420.0f;  // back wall
static const float Z_NEAR =  350.0f;  // near clipping (past paddle)

// Paddle lives right at the door entrance
static const float PAD_Z     =  310.0f;   // Z centre of paddle
static const float PAD_W     =   90.0f;   // square paddle
static const float PAD_H     =   90.0f;   // square paddle
static const float PAD_D     =   18.0f;   // depth
static const float PAD_SPEED =  400.0f;

// Bricks on the far wall, layers along +Z (toward player)
// Layer 0 = deepest into wall (touches back wall)
// Layer 2 = closest to player (hit first)
static const int   BRICK_ROWS   = 5;
static const int   BRICK_COLS   = 7;
static const int   BRICK_LAYERS = 3;
static const float BRICK_W      = 72.0f;
static const float BRICK_H      = 26.0f;
static const float BRICK_D      = 30.0f;
static const float BRICK_GAPXY  = 10.0f;
static const float BRICK_GAPZ   = 36.0f;   // between layers (toward player)
// Front face of layer 2 (closest) Z centre:
static const float BRICK_ZFRONT = -240.0f;

// Ball
static const float BALL_R     = 10.0f;
static const float BALL_SPEED = 320.0f;

// Timer
static const int   TARGET_FPS = 60;
static const float DT         = 1.0f / TARGET_FPS;

// ------------------------------------------------------------------
// Camera  – outside the room, looking straight in
// ------------------------------------------------------------------
static const float CAM_EX =   0.0f;
static const float CAM_EY =  40.0f;   // slightly above centre
static const float CAM_EZ = 700.0f;   // standing in the doorway, back a bit
static const float CAM_CX =   0.0f;
static const float CAM_CY = -20.0f;
static const float CAM_CZ =-200.0f;   // looking into the room

// ------------------------------------------------------------------
// Types
// ------------------------------------------------------------------
enum GameState { WAITING, RUNNING, GAME_OVER, WIN };

struct Ball3D   { float x,y,z, vx,vy,vz; };
struct Paddle3D { float x,y,z, w,h,d; };
struct Brick3D  { float x,y,z, w,h,d; bool alive; int layer; float cr,cg,cb; };

// ------------------------------------------------------------------
// Power-ups  (DX Ball style)
// ------------------------------------------------------------------
enum PowerupType {
    PU_WIDE_PAD,   // paddle wider  (cyan)
    PU_TALL_PAD,   // paddle taller (green)
    PU_TINY_PAD,   // paddle shrinks (red)    ← bad
    PU_SLOW_BALL,  // ball slows down (blue)
    PU_FAST_BALL,  // ball speeds up  (orange) ← bad
    PU_FIREBALL,   // ball passes through bricks (magenta)
    PU_BONUS,      // instant +10 score (gold)
    PU_COUNT
};

struct Powerup {
    float x, y, z;   // world position
    float vy;         // downward drift
    PowerupType type;
    bool alive;
};

// colours per type  (r,g,b)
static const float kPUColor[PU_COUNT][3] = {
    {0.00f,0.90f,0.90f},  // WIDE  – cyan
    {0.10f,0.85f,0.25f},  // TALL  – green
    {0.95f,0.10f,0.10f},  // TINY  – red
    {0.20f,0.40f,1.00f},  // SLOW  – blue
    {1.00f,0.50f,0.00f},  // FAST  – orange
    {0.90f,0.10f,0.90f},  // FIRE  – magenta
    {1.00f,0.85f,0.00f},  // BONUS – gold
};
static const char kPULabel[PU_COUNT] = { 'W','T','S','~','+','F','$' };
static const char* kPUName [PU_COUNT] = {
    "WIDE PADDLE","TALL PADDLE","TINY PADDLE [!]",
    "SLOW BALL","FAST BALL [!]","FIREBALL","BONUS +10"
};

// ------------------------------------------------------------------
// Global state
// ------------------------------------------------------------------
static GameState gState = WAITING;
static Ball3D    gBall;
static Paddle3D  gPaddle;
static std::vector<Brick3D> gBricks;
static int  gScore = 0;
static bool gLeft=false, gRight=false, gUp=false, gDown=false;

// ------ Power-up state ------
static std::vector<Powerup> gPowerups;

// Active timed effects
static float gWidePadTimer  = 0.f;
static float gTallPadTimer  = 0.f;
static float gTinyPadTimer  = 0.f;
static float gSlowTimer     = 0.f;
static float gFastTimer     = 0.f;
static float gFireTimer     = 0.f;
static bool  gFireball      = false;

// Baseline paddle sizes (restored when effects expire)
static float gPadBaseW = PAD_W;
static float gPadBaseH = PAD_H;

// HUD flash for last caught power-up
static float       gPUHudTimer = 0.f;
static std::string gPUHudName  = "";

// Row colours
static float kRowColor[BRICK_ROWS][3] = {
    {1.00f, 0.15f, 0.15f},   // red
    {1.00f, 0.55f, 0.00f},   // orange
    {0.95f, 0.90f, 0.00f},   // yellow
    {0.10f, 0.85f, 0.30f},   // green
    {0.15f, 0.40f, 1.00f},   // blue
};

// ------------------------------------------------------------------
// Geometry helpers
// ------------------------------------------------------------------
static void drawBox(float cx,float cy,float cz,
                    float hw,float hh,float hd,
                    float r,float g,float b,float a=1.0f)
{
    float x0=cx-hw,x1=cx+hw,y0=cy-hh,y1=cy+hh,z0=cz-hd,z1=cz+hd;
    bool blend=(a<0.999f);
    if(blend){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);}
    glColor4f(r,g,b,a);
    glBegin(GL_QUADS);
    // front (+Z) – brighter
    glNormal3f(0,0,1);
    glColor4f(r*1.0f,g*1.0f,b*1.0f,a);
    glVertex3f(x0,y0,z1);glVertex3f(x1,y0,z1);glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
    // back (-Z)
    glNormal3f(0,0,-1);
    glColor4f(r*0.55f,g*0.55f,b*0.55f,a);
    glVertex3f(x1,y0,z0);glVertex3f(x0,y0,z0);glVertex3f(x0,y1,z0);glVertex3f(x1,y1,z0);
    // left (-X)
    glNormal3f(-1,0,0);
    glColor4f(r*0.70f,g*0.70f,b*0.70f,a);
    glVertex3f(x0,y0,z0);glVertex3f(x0,y0,z1);glVertex3f(x0,y1,z1);glVertex3f(x0,y1,z0);
    // right (+X)
    glNormal3f(1,0,0);
    glColor4f(r*0.70f,g*0.70f,b*0.70f,a);
    glVertex3f(x1,y0,z1);glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);
    // top (+Y)
    glNormal3f(0,1,0);
    glColor4f(r*0.90f,g*0.90f,b*0.90f,a);
    glVertex3f(x0,y1,z1);glVertex3f(x1,y1,z1);glVertex3f(x1,y1,z0);glVertex3f(x0,y1,z0);
    // bottom (-Y)
    glNormal3f(0,-1,0);
    glColor4f(r*0.45f,g*0.45f,b*0.45f,a);
    glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);glVertex3f(x1,y0,z1);glVertex3f(x0,y0,z1);
    glEnd();
    if(blend) glDisable(GL_BLEND);
}

static void drawBoxWire(float cx,float cy,float cz,
                         float hw,float hh,float hd,
                         float r,float g,float b,float lw=1.0f)
{
    float x0=cx-hw,x1=cx+hw,y0=cy-hh,y1=cy+hh,z0=cz-hd,z1=cz+hd;
    glLineWidth(lw); glColor3f(r,g,b);
    glBegin(GL_LINES);
    glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);
    glVertex3f(x1,y0,z0);glVertex3f(x1,y0,z1);
    glVertex3f(x1,y0,z1);glVertex3f(x0,y0,z1);
    glVertex3f(x0,y0,z1);glVertex3f(x0,y0,z0);
    glVertex3f(x0,y1,z0);glVertex3f(x1,y1,z0);
    glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);
    glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
    glVertex3f(x0,y1,z1);glVertex3f(x0,y1,z0);
    glVertex3f(x0,y0,z0);glVertex3f(x0,y1,z0);
    glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);
    glVertex3f(x1,y0,z1);glVertex3f(x1,y1,z1);
    glVertex3f(x0,y0,z1);glVertex3f(x0,y1,z1);
    glEnd();
}

// ------------------------------------------------------------------
// 2D overlay helpers
// ------------------------------------------------------------------
static void beginOverlay()
{
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0,WIN_W,0,WIN_H);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING);
}
static void endOverlay()
{
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}
static float strW(const std::string&s,void*f)
{ float w=0; for(char c:s) w+=glutBitmapWidth(f,c); return w; }
static void drawStr(float x,float y,const std::string&s,void*f=GLUT_BITMAP_HELVETICA_18)
{ glRasterPos2f(x,y); for(char c:s) glutBitmapCharacter(f,c); }
static void drawStrC(float y,const std::string&s,void*f=GLUT_BITMAP_HELVETICA_18)
{ drawStr((WIN_W-strW(s,f))*0.5f,y,s,f); }
static void dimScreen(float a)
{
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0,0,0,a);
    glBegin(GL_QUADS);
    glVertex2f(0,0);glVertex2f(WIN_W,0);glVertex2f(WIN_W,WIN_H);glVertex2f(0,WIN_H);
    glEnd();
    glDisable(GL_BLEND);
}

// ------------------------------------------------------------------
// Init / Reset
// ------------------------------------------------------------------
static void initGame()
{
    gState=WAITING; gScore=0;
    gLeft=gRight=gUp=gDown=false;

    // Reset power-up state
    gPowerups.clear();
    gWidePadTimer=gTallPadTimer=gTinyPadTimer=0.f;
    gSlowTimer=gFastTimer=gFireTimer=0.f;
    gFireball=false;
    gPUHudTimer=0.f; gPUHudName="";
    gPadBaseW=PAD_W; gPadBaseH=PAD_H;

    gPaddle={ 0.0f, 0.0f, PAD_Z,  PAD_W, PAD_H, PAD_D };

    // Ball starts just in front of paddle centre, heading into the room
    gBall.x=0; gBall.y=0; gBall.z=PAD_Z - PAD_D*0.5f - BALL_R - 2.0f;
    float s=BALL_SPEED;
    gBall.vx= s*0.28f;
    gBall.vy= s*0.42f;
    gBall.vz=-s*0.86f;   // strong negative Z = toward far wall

    // Build bricks on far wall.
    // Layer 2 = closest to player (BRICK_ZFRONT), layer 0 = deepest
    gBricks.clear();
    float totalW = BRICK_COLS*BRICK_W + (BRICK_COLS-1)*BRICK_GAPXY;
    float totalH = BRICK_ROWS*BRICK_H + (BRICK_ROWS-1)*BRICK_GAPXY;
    float startX = -totalW*0.5f + BRICK_W*0.5f;
    float startY =  totalH*0.5f - BRICK_H*0.5f;

    for(int layer=0;layer<BRICK_LAYERS;++layer){
        // layer 2 = front = BRICK_ZFRONT
        // layer 0 = back  = BRICK_ZFRONT - 2*BRICK_GAPZ
        float bz = BRICK_ZFRONT - (BRICK_LAYERS-1-layer)*BRICK_GAPZ;
        float bright = 0.55f + layer*0.225f;  // front layer brightest

        for(int row=0;row<BRICK_ROWS;++row){
            float by = startY - row*(BRICK_H+BRICK_GAPXY);
            for(int col=0;col<BRICK_COLS;++col){
                Brick3D b;
                b.x=startX+col*(BRICK_W+BRICK_GAPXY);
                b.y=by; b.z=bz;
                b.w=BRICK_W; b.h=BRICK_H; b.d=BRICK_D;
                b.alive=true; b.layer=layer;
                b.cr=kRowColor[row][0]*bright;
                b.cg=kRowColor[row][1]*bright;
                b.cb=kRowColor[row][2]*bright;
                gBricks.push_back(b);
            }
        }
    }
}

// ------------------------------------------------------------------
// Draw the room (walls, floor, ceiling)
// ------------------------------------------------------------------
static void drawRoom()
{
    glDisable(GL_LIGHTING);

    // ---- Floor ----
    glColor3f(0.93f,0.93f,0.93f);
    glBegin(GL_QUADS);
    glVertex3f(-RX,-RY, Z_NEAR);
    glVertex3f( RX,-RY, Z_NEAR);
    glVertex3f( RX,-RY, Z_FAR);
    glVertex3f(-RX,-RY, Z_FAR);
    glEnd();
    // Floor grid
    glColor3f(0.75f,0.75f,0.78f); glLineWidth(0.8f);
    glBegin(GL_LINES);
    for(int i=-6;i<=6;++i){
        float x=i*50.0f;
        glVertex3f(x,-RY+1,Z_NEAR); glVertex3f(x,-RY+1,Z_FAR);
    }
    for(int j=0;j<16;++j){
        float z=Z_NEAR-j*46.0f;
        glVertex3f(-RX,-RY+1,z); glVertex3f(RX,-RY+1,z);
    }
    glEnd();

    // ---- Ceiling ----
    glColor3f(0.97f,0.97f,0.97f);
    glBegin(GL_QUADS);
    glVertex3f(-RX, RY, Z_NEAR);
    glVertex3f( RX, RY, Z_NEAR);
    glVertex3f( RX, RY, Z_FAR);
    glVertex3f(-RX, RY, Z_FAR);
    glEnd();
    // Ceiling grid (dim)
    glColor3f(0.80f,0.80f,0.82f); glLineWidth(0.6f);
    glBegin(GL_LINES);
    for(int i=-6;i<=6;++i){
        float x=i*50.0f;
        glVertex3f(x,RY-1,Z_NEAR); glVertex3f(x,RY-1,Z_FAR);
    }
    for(int j=0;j<16;++j){
        float z=Z_NEAR-j*46.0f;
        glVertex3f(-RX,RY-1,z); glVertex3f(RX,RY-1,z);
    }
    glEnd();

    // ---- Left wall ----
    glColor3f(0.90f,0.90f,0.90f);
    glBegin(GL_QUADS);
    glVertex3f(-RX,-RY, Z_NEAR);
    glVertex3f(-RX, RY, Z_NEAR);
    glVertex3f(-RX, RY, Z_FAR);
    glVertex3f(-RX,-RY, Z_FAR);
    glEnd();
    glColor3f(0.76f,0.76f,0.78f); glLineWidth(0.7f);
    glBegin(GL_LINES);
    for(int j=0;j<16;++j){
        float z=Z_NEAR-j*46.0f;
        glVertex3f(-RX+1,-RY,z); glVertex3f(-RX+1,RY,z);
    }
    glEnd();

    // ---- Right wall ----
    glColor3f(0.90f,0.90f,0.90f);
    glBegin(GL_QUADS);
    glVertex3f( RX,-RY, Z_NEAR);
    glVertex3f( RX, RY, Z_NEAR);
    glVertex3f( RX, RY, Z_FAR);
    glVertex3f( RX,-RY, Z_FAR);
    glEnd();
    glColor3f(0.76f,0.76f,0.78f); glLineWidth(0.7f);
    glBegin(GL_LINES);
    for(int j=0;j<16;++j){
        float z=Z_NEAR-j*46.0f;
        glVertex3f(RX-1,-RY,z); glVertex3f(RX-1,RY,z);
    }
    glEnd();

    // ---- Back wall (where bricks are) ----
    glColor3f(0.88f,0.88f,0.88f);
    glBegin(GL_QUADS);
    glVertex3f(-RX,-RY,Z_FAR);
    glVertex3f( RX,-RY,Z_FAR);
    glVertex3f( RX, RY,Z_FAR);
    glVertex3f(-RX, RY,Z_FAR);
    glEnd();

    // ---- Door frame (front opening) ----
    glLineWidth(2.0f);
    glColor3f(0.30f,0.30f,0.35f);
    glBegin(GL_LINE_LOOP);
    glVertex3f(-RX,-RY,Z_NEAR-2);
    glVertex3f( RX,-RY,Z_NEAR-2);
    glVertex3f( RX, RY,Z_NEAR-2);
    glVertex3f(-RX, RY,Z_NEAR-2);
    glEnd();

    // Edge rails where walls meet
    glLineWidth(1.2f);
    glColor3f(0.55f,0.55f,0.60f);
    glBegin(GL_LINES);
    glVertex3f(-RX,-RY,Z_NEAR); glVertex3f(-RX,-RY,Z_FAR);
    glVertex3f( RX,-RY,Z_NEAR); glVertex3f( RX,-RY,Z_FAR);
    glVertex3f(-RX, RY,Z_NEAR); glVertex3f(-RX, RY,Z_FAR);
    glVertex3f( RX, RY,Z_NEAR); glVertex3f( RX, RY,Z_FAR);
    glVertex3f(-RX,-RY,Z_FAR); glVertex3f(-RX, RY,Z_FAR);
    glVertex3f( RX,-RY,Z_FAR); glVertex3f( RX, RY,Z_FAR);
    glVertex3f(-RX,-RY,Z_FAR); glVertex3f( RX,-RY,Z_FAR);
    glVertex3f(-RX, RY,Z_FAR); glVertex3f( RX, RY,Z_FAR);
    glEnd();
}

// ------------------------------------------------------------------
// Draw the transparent glass paddle
// ------------------------------------------------------------------
static void drawPaddle()
{
    float cx=gPaddle.x, cy=gPaddle.y, cz=gPaddle.z;
    float hw=gPaddle.w*0.5f, hh=gPaddle.h*0.5f, hd=gPaddle.d*0.5f;
    float x0=cx-hw,x1=cx+hw, y0=cy-hh,y1=cy+hh, z0=cz-hd,z1=cz+hd;

    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

    // Back face (away from player)
    glColor4f(0.30f,0.78f,1.00f,0.08f);
    glBegin(GL_QUADS);
    glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);glVertex3f(x0,y1,z0);
    glEnd();
    // Side faces
    glColor4f(0.35f,0.80f,1.00f,0.10f);
    glBegin(GL_QUADS);
    glVertex3f(x0,y0,z0);glVertex3f(x0,y0,z1);glVertex3f(x0,y1,z1);glVertex3f(x0,y1,z0);
    glVertex3f(x1,y0,z1);glVertex3f(x1,y0,z0);glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);
    glEnd();
    // Top / Bottom
    glColor4f(0.60f,0.90f,1.00f,0.22f);
    glBegin(GL_QUADS);
    glVertex3f(x0,y1,z0);glVertex3f(x1,y1,z0);glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
    glEnd();
    glColor4f(0.25f,0.70f,1.00f,0.08f);
    glBegin(GL_QUADS);
    glVertex3f(x0,y0,z0);glVertex3f(x1,y0,z0);glVertex3f(x1,y0,z1);glVertex3f(x0,y0,z1);
    glEnd();
    // Front face (toward player) – most visible
    glColor4f(0.50f,0.88f,1.00f,0.18f);
    glBegin(GL_QUADS);
    glVertex3f(x0,y0,z1);glVertex3f(x1,y0,z1);glVertex3f(x1,y1,z1);glVertex3f(x0,y1,z1);
    glEnd();
    // Top specular streak
    glColor4f(1.00f,1.00f,1.00f,0.28f);
    float sx0=cx-hw*0.4f, sx1=cx+hw*0.4f;
    glBegin(GL_QUADS);
    glVertex3f(sx0,y1-0.5f,z0+1);glVertex3f(sx1,y1-0.5f,z0+1);
    glVertex3f(sx1,y1-0.5f,z1-1);glVertex3f(sx0,y1-0.5f,z1-1);
    glEnd();

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);

    // Neon outline
    drawBoxWire(cx,cy,cz,hw,hh,hd, 0.40f,0.95f,1.00f, 2.2f);
    // Soft outer glow
    drawBoxWire(cx,cy,cz,hw+2,hh+2,hd+2, 0.18f,0.50f,0.75f, 0.8f);
}

// ------------------------------------------------------------------
// Draw power-up capsules
// ------------------------------------------------------------------
static void drawPowerups()
{
    glDisable(GL_LIGHTING);
    for(const Powerup& p : gPowerups){
        if(!p.alive) continue;
        int t = (int)p.type;
        float r=kPUColor[t][0], g=kPUColor[t][1], b=kPUColor[t][2];
        // Capsule body (box)
        float hw=14.f,hh=9.f,hd=9.f;
        drawBox(p.x,p.y,p.z,hw,hh,hd,r,g,b,0.92f);
        drawBoxWire(p.x,p.y,p.z,hw,hh,hd,r*0.4f,g*0.4f,b*0.4f,1.5f);

        // Pulsing outer glow ring using line loop
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        float pulse = 0.45f + 0.35f*sinf((float)glutGet(GLUT_ELAPSED_TIME)*0.005f
                      + p.x*0.03f);
        glColor4f(r,g,b,pulse);
        glLineWidth(1.8f);
        glBegin(GL_LINE_LOOP);
        for(int i=0;i<20;i++){
            float a=i*3.14159f*2.f/20.f;
            glVertex3f(p.x+cosf(a)*(hw+4), p.y+sinf(a)*(hh+4), p.z);
        }
        glEnd();
        glDisable(GL_BLEND);
    }
}

// ------------------------------------------------------------------
// Display
// ------------------------------------------------------------------
static void display()
{
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    // Camera
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(55.0,(double)WIN_W/WIN_H,5.0,2000.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    gluLookAt(CAM_EX,CAM_EY,CAM_EZ, CAM_CX,CAM_CY,CAM_CZ, 0,1,0);
    glEnable(GL_DEPTH_TEST);

    // Lighting for bricks/ball
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE);
    GLfloat lpos[]={100,300,500,1};
    GLfloat lamb[]={0.28f,0.28f,0.35f,1};
    GLfloat ldif[]={1.00f,0.97f,0.92f,1};
    GLfloat lspc[]={1.00f,1.00f,1.00f,1};
    glLightfv(GL_LIGHT0,GL_POSITION,lpos);
    glLightfv(GL_LIGHT0,GL_AMBIENT ,lamb);
    glLightfv(GL_LIGHT0,GL_DIFFUSE ,ldif);
    glLightfv(GL_LIGHT0,GL_SPECULAR,lspc);
    glDisable(GL_LIGHTING);

    // ---- Room ----
    drawRoom();

    // ---- Ball floor shadow (light-projected) ----
    {
        // Light at (100,300,500). Project ball onto floor y=-RY.
        float lx=100.0f, ly=300.0f, lz=500.0f;
        float t = (-RY - ly) / (gBall.y - ly);
        float sx = lx + t*(gBall.x - lx);
        float sz = lz + t*(gBall.z - lz);
        float heightRatio = (gBall.y + RY) / (2.0f*RY);
        float sAlpha = 0.65f * (1.0f - heightRatio*0.8f);
        float sScale = 1.0f + heightRatio * 1.8f;
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.0f,0.0f,0.0f,sAlpha);
        glPushMatrix();
        glTranslatef(sx, -RY+0.8f, sz);
        glScalef(sScale, 0.01f, sScale);
        glutSolidSphere(BALL_R, 24, 16);
        glPopMatrix();
        glDisable(GL_BLEND);
    }

    // ---- Bricks  (back layers first) ----
    glEnable(GL_LIGHTING);
    for(int layer=0;layer<BRICK_LAYERS;++layer)
        for(const Brick3D&b:gBricks)
            if(b.layer==layer&&b.alive)
                drawBox(b.x,b.y,b.z,b.w*0.5f,b.h*0.5f,b.d*0.5f,b.cr,b.cg,b.cb);
    glDisable(GL_LIGHTING);
    for(const Brick3D&b:gBricks)
        if(b.alive)
            drawBoxWire(b.x,b.y,b.z,b.w*0.5f,b.h*0.5f,b.d*0.5f,
                        b.cr*0.35f,b.cg*0.35f,b.cb*0.35f,1.0f);

    // ---- Ball ----
    glEnable(GL_LIGHTING);
    // Ball – shiny black (or fiery orange when fireball active)
    GLfloat ballSpec[]={1.0f,1.0f,1.0f,1.0f};
    GLfloat ballShin[]={128.0f};
    GLfloat ballAmb[] ={0.02f,0.02f,0.02f,1.0f};
    glMaterialfv(GL_FRONT,GL_SPECULAR,ballSpec);
    glMaterialfv(GL_FRONT,GL_SHININESS,ballShin);
    glMaterialfv(GL_FRONT,GL_AMBIENT,ballAmb);
    if(gFireball) glColor3f(1.0f,0.35f,0.0f);   // orange fireball
    else          glColor3f(0.0f,0.0f,0.0f);      // black ball
    glPushMatrix(); glTranslatef(gBall.x,gBall.y,gBall.z);
    glutSolidSphere(BALL_R,40,32); glPopMatrix();
    GLfloat noSpec[]={0.0f,0.0f,0.0f,1.0f};
    GLfloat noShin[]={0.0f};
    GLfloat defAmb[]={0.2f,0.2f,0.2f,1.0f};
    glMaterialfv(GL_FRONT,GL_SPECULAR,noSpec);
    glMaterialfv(GL_FRONT,GL_SHININESS,noShin);
    glMaterialfv(GL_FRONT,GL_AMBIENT,defAmb);
    glDisable(GL_LIGHTING);

    // ---- Paddle (draw last so transparency blends correctly) ----
    drawPaddle();

    // ---- Ball projection guide on paddle front face ----
    // Shows exactly where the ball will arrive so user can position the paddle
    {
        float dotZ = PAD_Z - PAD_D*0.5f - 1.5f;
        float px = gBall.x, py = gBall.y;
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

        // Crosshair lines
        glLineWidth(1.6f);
        glColor4f(0.90f, 0.10f, 0.10f, 0.85f);
        glBegin(GL_LINES);
        glVertex3f(px-30.0f, py,        dotZ); glVertex3f(px+30.0f, py,        dotZ);
        glVertex3f(px,        py-30.0f, dotZ); glVertex3f(px,        py+30.0f, dotZ);
        glEnd();
        // Outer circle ring (approximated with line loop)
        glLineWidth(1.2f);
        glColor4f(0.90f, 0.10f, 0.10f, 0.60f);
        glBegin(GL_LINE_LOOP);
        for(int i=0;i<32;i++){
            float a = i*3.14159f*2.0f/32.0f;
            glVertex3f(px + cosf(a)*12.0f, py + sinf(a)*12.0f, dotZ);
        }
        glEnd();
        // Filled centre dot
        glColor4f(1.0f, 0.0f, 0.0f, 0.95f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(px, py, dotZ);
        for(int i=0;i<=16;i++){
            float a = i*3.14159f*2.0f/16.0f;
            glVertex3f(px + cosf(a)*3.5f, py + sinf(a)*3.5f, dotZ);
        }
        glEnd();
        glDisable(GL_BLEND);
    }

    // ---- Power-up capsules ----
    drawPowerups();

    beginOverlay();
    glColor3f(0.0f,0.0f,0.0f);
    drawStr(12,WIN_H-30,"Score: "+std::to_string(gScore));
    int alive=0; for(auto&b:gBricks) if(b.alive)++alive;
    glColor3f(0.10f,0.10f,0.50f);
    drawStr(12,WIN_H-54,"Bricks left: "+std::to_string(alive),
            GLUT_BITMAP_HELVETICA_12);

    // Active power-up timers
    int row=0;
    auto drawEffect=[&](const std::string&name,float t,float r,float g,float b){
        if(t<=0.f) return;
        glColor3f(r,g,b);
        std::string s=name+"  "+std::to_string((int)ceilf(t))+"s";
        drawStr(12, WIN_H-80-row*18, s, GLUT_BITMAP_HELVETICA_12);
        ++row;
    };
    drawEffect("WIDE PAD",  gWidePadTimer, 0.00f,0.70f,0.70f);
    drawEffect("TALL PAD",  gTallPadTimer, 0.15f,0.75f,0.20f);
    drawEffect("TINY PAD",  gTinyPadTimer, 0.85f,0.10f,0.10f);
    drawEffect("SLOW BALL", gSlowTimer,    0.20f,0.35f,0.90f);
    drawEffect("FAST BALL", gFastTimer,    0.90f,0.45f,0.00f);
    drawEffect("FIREBALL",  gFireTimer,    0.80f,0.10f,0.80f);

    // Flash recently caught power-up name centred on screen
    if(gPUHudTimer>0.f){
        float alpha = (gPUHudTimer>1.f) ? 1.f : gPUHudTimer;
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1.0f,0.9f,0.1f,alpha);
        drawStrC(WIN_H*0.72f, gPUHudName, GLUT_BITMAP_TIMES_ROMAN_24);
        glDisable(GL_BLEND);
    }

    glColor3f(0.25f,0.25f,0.35f);
    std::string hint1="A/D  Left/Right";
    std::string hint2="W/S  Up/Down";
    drawStr(WIN_W-strW(hint1,GLUT_BITMAP_HELVETICA_12)-12,WIN_H-22,
            hint1,GLUT_BITMAP_HELVETICA_12);
    drawStr(WIN_W-strW(hint2,GLUT_BITMAP_HELVETICA_12)-12,WIN_H-38,
            hint2,GLUT_BITMAP_HELVETICA_12);

    if(gState==WAITING){
        dimScreen(0.50f);
        glColor3f(1.0f,0.86f,0.0f);
        drawStrC(WIN_H*0.60f,"3D  BRICK  BREAKER",GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(0.88f,0.90f,1.00f);
        drawStrC(WIN_H*0.51f,"Click to Start");
        drawStrC(WIN_H*0.44f,"A/D  or  \xe2\x86\x90/\xe2\x86\x92   move paddle left/right");
        drawStrC(WIN_H*0.38f,"W/S  or  \xe2\x86\x91/\xe2\x86\x93   move paddle up/down");
        drawStrC(WIN_H*0.32f,"Break outer brick layers to reach the wall!");
    } else if(gState==GAME_OVER){
        dimScreen(0.58f);
        glColor3f(1.0f,0.18f,0.18f);
        drawStrC(WIN_H*0.58f,"GAME  OVER",GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(1,1,1);
        drawStrC(WIN_H*0.48f,"Final Score:  "+std::to_string(gScore));
        drawStrC(WIN_H*0.41f,"Press  R  to Restart");
    } else if(gState==WIN){
        dimScreen(0.52f);
        glColor3f(0.20f,1.00f,0.52f);
        drawStrC(WIN_H*0.58f,"YOU  WIN!",GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(1,1,1);
        drawStrC(WIN_H*0.48f,"Score:  "+std::to_string(gScore));
        drawStrC(WIN_H*0.41f,"Press  R  to Play Again");
    }
    endOverlay();
    glutSwapBuffers();
}

// ------------------------------------------------------------------
// Update
// ------------------------------------------------------------------
static void update(int)
{
    if(gState==RUNNING)
    {
        // Paddle movement (4 directions)
        if(gLeft){
            gPaddle.x-=PAD_SPEED*DT;
            if(gPaddle.x-gPaddle.w*0.5f<-RX) gPaddle.x=-RX+gPaddle.w*0.5f;
        }
        if(gRight){
            gPaddle.x+=PAD_SPEED*DT;
            if(gPaddle.x+gPaddle.w*0.5f>RX) gPaddle.x=RX-gPaddle.w*0.5f;
        }
        if(gUp){
            gPaddle.y+=PAD_SPEED*DT;
            if(gPaddle.y+gPaddle.h*0.5f>RY) gPaddle.y=RY-gPaddle.h*0.5f;
        }
        if(gDown){
            gPaddle.y-=PAD_SPEED*DT;
            if(gPaddle.y-gPaddle.h*0.5f<-RY) gPaddle.y=-RY+gPaddle.h*0.5f;
        }

        // Ball movement
        gBall.x+=gBall.vx*DT;
        gBall.y+=gBall.vy*DT;
        gBall.z+=gBall.vz*DT;

        // Left / Right walls
        if(gBall.x-BALL_R<-RX){gBall.x=-RX+BALL_R; gBall.vx= fabsf(gBall.vx);}
        if(gBall.x+BALL_R> RX){gBall.x= RX-BALL_R; gBall.vx=-fabsf(gBall.vx);}
        // Ceiling / Floor
        if(gBall.y+BALL_R> RY){gBall.y= RY-BALL_R; gBall.vy=-fabsf(gBall.vy);}
        if(gBall.y-BALL_R<-RY){gBall.y=-RY+BALL_R; gBall.vy= fabsf(gBall.vy);}
        // Back wall
        if(gBall.z-BALL_R<Z_FAR){gBall.z=Z_FAR+BALL_R; gBall.vz= fabsf(gBall.vz);}
        // Front boundary (past the door — lose condition)
        if(gBall.z+BALL_R>PAD_Z+gPaddle.d*0.5f+60.0f){
            gState=GAME_OVER;
            glutPostRedisplay();
            glutTimerFunc(1000/TARGET_FPS,update,0);
            return;
        }

        // Paddle collision (ball coming toward player, vz > 0)
        if(gBall.vz>0){
            float px0=gPaddle.x-gPaddle.w*0.5f, px1=gPaddle.x+gPaddle.w*0.5f;
            float py0=gPaddle.y-gPaddle.h*0.5f, py1=gPaddle.y+gPaddle.h*0.5f;
            float pz0=gPaddle.z-gPaddle.d*0.5f, pz1=gPaddle.z+gPaddle.d*0.5f;
            if(gBall.x+BALL_R>px0 && gBall.x-BALL_R<px1 &&
               gBall.y+BALL_R>py0 && gBall.y-BALL_R<py1 &&
               gBall.z+BALL_R>pz0 && gBall.z-BALL_R<pz1)
            {
                gBall.z=pz0-BALL_R-0.5f;
                gBall.vz=-fabsf(gBall.vz);
                // Deflect X and Y based on hit offset
                float tx=(gBall.x-gPaddle.x)/(gPaddle.w*0.5f);
                float ty=(gBall.y-gPaddle.y)/(gPaddle.h*0.5f);
                gBall.vx=tx*BALL_SPEED*0.70f;
                gBall.vy=ty*BALL_SPEED*0.50f;
                float spd=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                if(spd>0){gBall.vx=gBall.vx/spd*BALL_SPEED;
                           gBall.vy=gBall.vy/spd*BALL_SPEED;
                           gBall.vz=gBall.vz/spd*BALL_SPEED;}
            }
        }

        // Brick collisions – only front-most alive layer at each XY hits
        int remaining=0; bool hit=false;
        for(Brick3D&b:gBricks){
            if(!b.alive) continue;
            ++remaining;
            if(hit) continue;
            // Shielded?
            bool blocked=false;
            for(const Brick3D&o:gBricks){
                if(&o==&b||!o.alive) continue;
                if(o.layer>b.layer && fabsf(o.x-b.x)<1.f && fabsf(o.y-b.y)<1.f)
                { blocked=true; break; }
            }
            if(blocked) continue;
            // Circle–box test
            float cx=fmaxf(b.x-b.w*0.5f,fminf(gBall.x,b.x+b.w*0.5f));
            float cy=fmaxf(b.y-b.h*0.5f,fminf(gBall.y,b.y+b.h*0.5f));
            float cz=fmaxf(b.z-b.d*0.5f,fminf(gBall.z,b.z+b.d*0.5f));
            float dx=gBall.x-cx, dy=gBall.y-cy, dz=gBall.z-cz;
            if(dx*dx+dy*dy+dz*dz<BALL_R*BALL_R){
                b.alive=false; --remaining; ++gScore; hit=true;
                // Spawn power-up with ~33% chance
                if(rand()%3==0){
                    Powerup pu;
                    pu.x=b.x; pu.y=b.y; pu.z=b.z;
                    pu.vy = -18.f;   // slow downward drift
                    pu.type=(PowerupType)(rand()%PU_COUNT);
                    pu.alive=true;
                    gPowerups.push_back(pu);
                }
                if(!gFireball){
                    float oX=(b.w*0.5f+BALL_R)-fabsf(gBall.x-b.x);
                    float oY=(b.h*0.5f+BALL_R)-fabsf(gBall.y-b.y);
                    float oZ=(b.d*0.5f+BALL_R)-fabsf(gBall.z-b.z);
                    if(oX<oY&&oX<oZ)      gBall.vx=-gBall.vx;
                    else if(oY<oX&&oY<oZ) gBall.vy=-gBall.vy;
                    else                   gBall.vz=-gBall.vz;
                }
                // Fireball: keep going, don't bounce
            }
        }
        if(remaining==0) gState=WIN;

        // ---- Move power-ups toward player & check paddle catch ----
        static const float PU_VZ = 110.0f;  // world units / sec toward player
        for(Powerup&pu : gPowerups){
            if(!pu.alive) continue;
            pu.z  += PU_VZ * DT;
            pu.y  += pu.vy * DT;
            // Remove if flew past player or off-screen
            if(pu.z > PAD_Z + 60.f || pu.y < -RY-30.f){
                pu.alive=false; continue;
            }
            // Catch: overlap with paddle box
            float phw=gPaddle.w*0.5f+14.f, phh=gPaddle.h*0.5f+9.f;
            float phd=gPaddle.d*0.5f+9.f;
            if(fabsf(pu.x-gPaddle.x)<phw &&
               fabsf(pu.y-gPaddle.y)<phh &&
               fabsf(pu.z-gPaddle.z)<phd)
            {
                pu.alive=false;
                static const float EFFECT_DURATION=10.0f;
                gPUHudName  = kPUName[pu.type];
                gPUHudTimer = 2.5f;
                // Apply effect
                switch(pu.type){
                case PU_WIDE_PAD:
                    // Restore previous pad-W first
                    if(gWidePadTimer>0.f||gTinyPadTimer>0.f){
                        gPaddle.w=gPadBaseW; gPaddle.h=gPadBaseH;
                        gTinyPadTimer=0.f;
                    }
                    gPaddle.w=gPadBaseW*1.85f;
                    gWidePadTimer=EFFECT_DURATION; break;
                case PU_TALL_PAD:
                    if(gTallPadTimer>0.f||gTinyPadTimer>0.f){
                        gPaddle.w=gPadBaseW; gPaddle.h=gPadBaseH;
                        gTinyPadTimer=0.f;
                    }
                    gPaddle.h=gPadBaseH*1.85f;
                    gTallPadTimer=EFFECT_DURATION; break;
                case PU_TINY_PAD:
                    gPaddle.w=gPadBaseW; gPaddle.h=gPadBaseH;
                    gWidePadTimer=0.f; gTallPadTimer=0.f;
                    gPaddle.w=gPadBaseW*0.50f;
                    gPaddle.h=gPadBaseH*0.50f;
                    gTinyPadTimer=EFFECT_DURATION; break;
                case PU_SLOW_BALL:{
                    if(gFastTimer>0.f){
                        float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                        float ns=BALL_SPEED; float sc=ns/sp;
                        gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc;
                        gFastTimer=0.f;
                    }
                    float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                    float sc=(BALL_SPEED*0.55f)/sp;
                    gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc;
                    gSlowTimer=EFFECT_DURATION; break;}
                case PU_FAST_BALL:{
                    if(gSlowTimer>0.f){
                        float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                        float sc=BALL_SPEED/sp;
                        gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc;
                        gSlowTimer=0.f;
                    }
                    float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                    float sc=(BALL_SPEED*1.65f)/sp;
                    gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc;
                    gFastTimer=EFFECT_DURATION; break;}
                case PU_FIREBALL:
                    gFireball=true;
                    gFireTimer=EFFECT_DURATION; break;
                case PU_BONUS:
                    gScore+=10; break;
                default: break;
                }
            }
        }

        // ---- Decay effect timers ----
        if(gWidePadTimer>0.f){
            gWidePadTimer-=DT;
            if(gWidePadTimer<=0.f){ gWidePadTimer=0.f; gPaddle.w=gPadBaseW; }
        }
        if(gTallPadTimer>0.f){
            gTallPadTimer-=DT;
            if(gTallPadTimer<=0.f){ gTallPadTimer=0.f; gPaddle.h=gPadBaseH; }
        }
        if(gTinyPadTimer>0.f){
            gTinyPadTimer-=DT;
            if(gTinyPadTimer<=0.f){
                gTinyPadTimer=0.f;
                gPaddle.w=gPadBaseW; gPaddle.h=gPadBaseH;
            }
        }
        if(gSlowTimer>0.f){
            gSlowTimer-=DT;
            if(gSlowTimer<=0.f){
                gSlowTimer=0.f;
                float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                if(sp>0.f){ float sc=BALL_SPEED/sp; gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc; }
            }
        }
        if(gFastTimer>0.f){
            gFastTimer-=DT;
            if(gFastTimer<=0.f){
                gFastTimer=0.f;
                float sp=sqrtf(gBall.vx*gBall.vx+gBall.vy*gBall.vy+gBall.vz*gBall.vz);
                if(sp>0.f){ float sc=BALL_SPEED/sp; gBall.vx*=sc; gBall.vy*=sc; gBall.vz*=sc; }
            }
        }
        if(gFireTimer>0.f){
            gFireTimer-=DT;
            if(gFireTimer<=0.f){ gFireTimer=0.f; gFireball=false; }
        }
        if(gPUHudTimer>0.f) gPUHudTimer-=DT;
    }

    glutPostRedisplay();
    glutTimerFunc(1000/TARGET_FPS,update,0);
}

// ------------------------------------------------------------------
// Input
// ------------------------------------------------------------------
static void keyDown(unsigned char k,int,int){
    switch(k){
        case 'a':case 'A': gLeft =true; break;
        case 'd':case 'D': gRight=true; break;
        case 'w':case 'W': gUp   =true; break;
        case 's':case 'S': gDown =true; break;
        case 'r':case 'R': if(gState==GAME_OVER||gState==WIN) initGame(); break;
        case 27: exit(0);
    }
}
static void keyUp(unsigned char k,int,int){
    switch(k){
        case 'a':case 'A': gLeft =false; break;
        case 'd':case 'D': gRight=false; break;
        case 'w':case 'W': gUp   =false; break;
        case 's':case 'S': gDown =false; break;
    }
}
static void specialDown(int k,int,int){
    if(k==GLUT_KEY_LEFT)  gLeft =true;
    if(k==GLUT_KEY_RIGHT) gRight=true;
    if(k==GLUT_KEY_UP)    gUp   =true;
    if(k==GLUT_KEY_DOWN)  gDown =true;
}
static void specialUp(int k,int,int){
    if(k==GLUT_KEY_LEFT)  gLeft =false;
    if(k==GLUT_KEY_RIGHT) gRight=false;
    if(k==GLUT_KEY_UP)    gUp   =false;
    if(k==GLUT_KEY_DOWN)  gDown =false;
}
static void mouseClick(int btn,int st,int,int){
    if(btn==GLUT_LEFT_BUTTON&&st==GLUT_DOWN&&gState==WAITING) gState=RUNNING;
}
static void reshape(int w,int h){ if(h==0)h=1; WIN_W=w; WIN_H=h; glViewport(0,0,w,h); }

// ------------------------------------------------------------------
// Main
// ------------------------------------------------------------------
int main(int argc,char**argv){
    srand((unsigned)time(nullptr));
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH|GLUT_MULTISAMPLE);
    glutInitWindowSize(WIN_W,WIN_H);
    glutInitWindowPosition(80,50);
    glutCreateWindow("3D Brick Breaker – Room View");
    glutFullScreen();
    glClearColor(1.0f,1.0f,1.0f,1.0f);
    glEnable(GL_DEPTH_TEST);
    // Antialiasing & quality
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glShadeModel(GL_SMOOTH);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouseClick);
    initGame();
    glutTimerFunc(1000/TARGET_FPS,update,0);
    glutMainLoop();
    return 0;
}
