// ============================================================
//  Brick Breaker  –  OpenGL / GLUT
//  Compile (Linux):
//    g++ main.cpp -lGL -lGLU -lglut -o game && ./game
// ============================================================

#include <GL/glut.h>
#include <cmath>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstdio>

// ------------------------------------------------------------------
// Window & viewport
// ------------------------------------------------------------------
static const int WIN_W = 800;
static const int WIN_H = 600;

// ------------------------------------------------------------------
// Game constants
// ------------------------------------------------------------------
static const int   BRICK_ROWS    = 6;
static const int   BRICK_COLS    = 10;
static const float BRICK_W       = 68.0f;
static const float BRICK_H       = 22.0f;
static const float BRICK_PAD     = 6.0f;          // gap between bricks
static const float BRICK_MARGIN  = 21.0f;          // left margin
static const float BRICK_TOP     = 530.0f;          // y of top row's bottom edge

static const float PADDLE_W      = 120.0f;
static const float PADDLE_H      = 14.0f;
static const float PADDLE_Y      = 28.0f;          // y of paddle bottom edge
static const float PADDLE_SPEED  = 480.0f;          // px / second

static const float BALL_R        = 9.0f;
static const float BALL_SPEED    = 310.0f;          // px / second (magnitude)

static const int   TARGET_FPS    = 60;
static const float DT            = 1.0f / TARGET_FPS;

// ------------------------------------------------------------------
// Types
// ------------------------------------------------------------------
enum GameState { WAITING, RUNNING, GAME_OVER, WIN };

struct Ball   { float x, y, r, vx, vy; };
struct Paddle { float x, y, w, h; };
struct Brick  { float x, y, w, h; bool alive; float cr, cg, cb; };

// ------------------------------------------------------------------
// Game state
// ------------------------------------------------------------------
static GameState        gState = WAITING;
static Ball             gBall;
static Paddle           gPaddle;
static std::vector<Brick> gBricks;
static int              gScore = 0;
static bool             gLeft  = false;
static bool             gRight = false;

// Row colours (bottom row = index 0 when counting from bottom)
static float kRowColor[BRICK_ROWS][3] = {
    { 0.55f, 0.00f, 0.90f },   // row 5  violet
    { 0.10f, 0.45f, 1.00f },   // row 4  blue
    { 0.00f, 0.80f, 0.35f },   // row 3  green
    { 1.00f, 0.90f, 0.00f },   // row 2  yellow
    { 1.00f, 0.55f, 0.00f },   // row 1  orange
    { 1.00f, 0.18f, 0.18f },   // row 0  red  (top)
};

// ------------------------------------------------------------------
// Helpers
// ------------------------------------------------------------------
static void drawQuad(float x, float y, float w, float h)
{
    glBegin(GL_QUADS);
        glVertex2f(x,     y    );
        glVertex2f(x + w, y    );
        glVertex2f(x + w, y + h);
        glVertex2f(x,     y + h);
    glEnd();
}

static void drawQuadOutline(float x, float y, float w, float h)
{
    glBegin(GL_LINE_LOOP);
        glVertex2f(x,     y    );
        glVertex2f(x + w, y    );
        glVertex2f(x + w, y + h);
        glVertex2f(x,     y + h);
    glEnd();
}

static void drawCircle(float cx, float cy, float r, int segs = 40)
{
    glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        for (int i = 0; i <= segs; ++i) {
            float a = i * 2.0f * (float)M_PI / segs;
            glVertex2f(cx + r * cosf(a), cy + r * sinf(a));
        }
    glEnd();
}

// Bitmap string – small font
static void drawString(float x, float y, const std::string& s,
                        void* font = GLUT_BITMAP_HELVETICA_18)
{
    glRasterPos2f(x, y);
    for (char c : s) glutBitmapCharacter(font, c);
}

// Bitmap string – large font
static void drawStringLarge(float x, float y, const std::string& s)
{
    glRasterPos2f(x, y);
    for (char c : s) glutBitmapCharacter(GLUT_BITMAP_TIMES_ROMAN_24, c);
}

// Approximate pixel width of a string (for centering)
static float stringWidth(const std::string& s,
                          void* font = GLUT_BITMAP_HELVETICA_18)
{
    float w = 0;
    for (char c : s) w += glutBitmapWidth(font, c);
    return w;
}

static float stringWidthLarge(const std::string& s)
{
    float w = 0;
    for (char c : s) w += glutBitmapWidth(GLUT_BITMAP_TIMES_ROMAN_24, c);
    return w;
}

// Draw centred text helpers
static void drawCentred(float cy, const std::string& s,
                         void* font = GLUT_BITMAP_HELVETICA_18)
{
    float x = (WIN_W - stringWidth(s, font)) * 0.5f;
    glRasterPos2f(x, cy);
    for (char c : s) glutBitmapCharacter(font, c);
}

static void drawCentredLarge(float cy, const std::string& s)
{
    float x = (WIN_W - stringWidthLarge(s)) * 0.5f;
    drawStringLarge(x, cy, s);
}

// ------------------------------------------------------------------
// Init / Reset
// ------------------------------------------------------------------
static void initGame()
{
    gState = WAITING;
    gScore = 0;
    gLeft  = false;
    gRight = false;

    // Paddle – centred at bottom
    gPaddle.w = PADDLE_W;
    gPaddle.h = PADDLE_H;
    gPaddle.x = (WIN_W - PADDLE_W) * 0.5f;
    gPaddle.y = PADDLE_Y;

    // Ball – resting just above paddle centre
    gBall.r  = BALL_R;
    gBall.x  = gPaddle.x + PADDLE_W * 0.5f;
    gBall.y  = PADDLE_Y + PADDLE_H + BALL_R + 1.0f;
    // Launch diagonally up-right
    gBall.vx = BALL_SPEED * 0.55f;
    gBall.vy = BALL_SPEED * 0.83f;

    // Bricks  – rows built top-to-bottom (row 0 at top = highest y)
    gBricks.clear();
    gBricks.reserve(BRICK_ROWS * BRICK_COLS);
    for (int row = 0; row < BRICK_ROWS; ++row) {
        // row 0 is visually at the top
        float by = BRICK_TOP - row * (BRICK_H + BRICK_PAD);
        for (int col = 0; col < BRICK_COLS; ++col) {
            Brick b;
            b.x = BRICK_MARGIN + col * (BRICK_W + BRICK_PAD);
            b.y = by;
            b.w = BRICK_W;
            b.h = BRICK_H;
            b.alive = true;
            b.cr = kRowColor[row][0];
            b.cg = kRowColor[row][1];
            b.cb = kRowColor[row][2];
            gBricks.push_back(b);
        }
    }
}

// ------------------------------------------------------------------
// GLUT callbacks
// ------------------------------------------------------------------

// ---- display -------------------------------------------------------
static void display()
{
    glClear(GL_COLOR_BUFFER_BIT);

    // === Background ===
    glColor3f(0.06f, 0.06f, 0.10f);
    drawQuad(0, 0, WIN_W, WIN_H);

    // === Bricks ===
    for (const Brick& b : gBricks) {
        if (!b.alive) continue;

        glColor3f(b.cr, b.cg, b.cb);
        drawQuad(b.x, b.y, b.w, b.h);

        // Highlight strip (top third)
        glColor4f(1.0f, 1.0f, 1.0f, 0.25f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        drawQuad(b.x + 2, b.y + b.h * 0.65f, b.w - 4, b.h * 0.28f);
        glDisable(GL_BLEND);

        // Outline
        glLineWidth(1.0f);
        glColor3f(b.cr * 0.55f, b.cg * 0.55f, b.cb * 0.55f);
        drawQuadOutline(b.x, b.y, b.w, b.h);
    }

    // === Paddle ===
    glColor3f(0.25f, 0.65f, 1.00f);
    drawQuad(gPaddle.x, gPaddle.y, gPaddle.w, gPaddle.h);
    // Sheen
    glColor3f(0.70f, 0.92f, 1.00f);
    drawQuad(gPaddle.x + 3,
             gPaddle.y + gPaddle.h * 0.60f,
             gPaddle.w - 6,
             gPaddle.h * 0.28f);

    // === Ball ===
    glColor3f(1.0f, 1.0f, 1.0f);
    drawCircle(gBall.x, gBall.y, gBall.r);
    // Small specular spot
    glColor3f(0.7f, 0.85f, 1.0f);
    drawCircle(gBall.x - gBall.r * 0.30f,
               gBall.y + gBall.r * 0.30f,
               gBall.r * 0.35f, 16);

    // === HUD – score (top-left) ===
    glColor3f(1.0f, 1.0f, 1.0f);
    drawString(10, WIN_H - 26, "Score: " + std::to_string(gScore));

    // === HUD – controls hint (top-right) ===
    glColor3f(0.55f, 0.55f, 0.65f);
    std::string hint = "A/D or \x1b/\x1a  Move";
    drawString(WIN_W - stringWidth(hint, GLUT_BITMAP_HELVETICA_12) - 10,
               WIN_H - 22, hint, GLUT_BITMAP_HELVETICA_12);

    // === Overlay messages ===
    if (gState == WAITING) {
        // Dim overlay
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
        drawQuad(0, 0, WIN_W, WIN_H);
        glDisable(GL_BLEND);

        glColor3f(1.0f, 0.85f, 0.0f);
        drawCentredLarge(WIN_H * 0.52f, "BRICK  BREAKER");

        glColor3f(0.9f, 0.9f, 0.9f);
        drawCentred(WIN_H * 0.44f, "Click anywhere to start");
        drawCentred(WIN_H * 0.38f, "A / D  or  Arrow keys to move");
    }
    else if (gState == GAME_OVER) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
        drawQuad(0, 0, WIN_W, WIN_H);
        glDisable(GL_BLEND);

        glColor3f(1.0f, 0.22f, 0.22f);
        drawCentredLarge(WIN_H * 0.55f, "GAME  OVER");

        glColor3f(1.0f, 1.0f, 1.0f);
        drawCentred(WIN_H * 0.46f,
                    "Final Score:  " + std::to_string(gScore));
        drawCentred(WIN_H * 0.38f, "Press  R  to Restart");
    }
    else if (gState == WIN) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(0.0f, 0.0f, 0.0f, 0.50f);
        drawQuad(0, 0, WIN_W, WIN_H);
        glDisable(GL_BLEND);

        glColor3f(0.20f, 1.00f, 0.50f);
        drawCentredLarge(WIN_H * 0.55f, "YOU  WIN!");

        glColor3f(1.0f, 1.0f, 1.0f);
        drawCentred(WIN_H * 0.46f,
                    "Score:  " + std::to_string(gScore));
        drawCentred(WIN_H * 0.38f, "Press  R  to Play Again");
    }

    glutSwapBuffers();
}

// ---- timer / update ------------------------------------------------
static void update(int /*value*/)
{
    if (gState == RUNNING) {

        // --- Paddle movement ---
        if (gLeft) {
            gPaddle.x -= PADDLE_SPEED * DT;
            if (gPaddle.x < 0) gPaddle.x = 0;
        }
        if (gRight) {
            gPaddle.x += PADDLE_SPEED * DT;
            if (gPaddle.x + gPaddle.w > WIN_W)
                gPaddle.x = WIN_W - gPaddle.w;
        }

        // --- Ball movement ---
        gBall.x += gBall.vx * DT;
        gBall.y += gBall.vy * DT;

        // --- Wall collisions ---
        if (gBall.x - gBall.r < 0) {
            gBall.x  =  gBall.r;
            gBall.vx =  fabsf(gBall.vx);
        }
        if (gBall.x + gBall.r > WIN_W) {
            gBall.x  =  WIN_W - gBall.r;
            gBall.vx = -fabsf(gBall.vx);
        }
        if (gBall.y + gBall.r > WIN_H) {
            gBall.y  =  WIN_H - gBall.r;
            gBall.vy = -fabsf(gBall.vy);
        }

        // --- Bottom boundary → GAME OVER ---
        if (gBall.y - gBall.r < 0) {
            gState = GAME_OVER;
            glutPostRedisplay();
            glutTimerFunc(1000 / TARGET_FPS, update, 0);
            return;
        }

        // --- Paddle collision ---
        if (gBall.vy < 0 &&
            gBall.x + gBall.r > gPaddle.x &&
            gBall.x - gBall.r < gPaddle.x + gPaddle.w &&
            gBall.y - gBall.r < gPaddle.y + gPaddle.h &&
            gBall.y + gBall.r > gPaddle.y)
        {
            // Push ball just above paddle
            gBall.y = gPaddle.y + gPaddle.h + gBall.r + 0.5f;
            gBall.vy = fabsf(gBall.vy);

            // Deflect based on hit position (–1 … +1 across paddle width)
            float t  = (gBall.x - gPaddle.x) / gPaddle.w; // 0…1
            float nx = (t - 0.5f) * 2.0f;                  // –1…+1

            // Blend deflection: keep some original vx, override partially
            gBall.vx = nx * BALL_SPEED * 0.85f;

            // Normalise to constant speed
            float spd = sqrtf(gBall.vx * gBall.vx + gBall.vy * gBall.vy);
            if (spd > 0.0f) {
                gBall.vx = gBall.vx / spd * BALL_SPEED;
                gBall.vy = gBall.vy / spd * BALL_SPEED;
            }
        }

        // --- Brick collisions ---
        int bricksRemaining = 0;
        for (Brick& b : gBricks) {
            if (!b.alive) continue;
            ++bricksRemaining;

            // Find closest point on brick rect to ball centre
            float cx = fmaxf(b.x, fminf(gBall.x, b.x + b.w));
            float cy = fmaxf(b.y, fminf(gBall.y, b.y + b.h));
            float dx = gBall.x - cx;
            float dy = gBall.y - cy;

            if (dx * dx + dy * dy < gBall.r * gBall.r) {
                b.alive = false;
                --bricksRemaining;
                ++gScore;

                // Determine bounce axis using penetration depth
                float halfW  = b.w * 0.5f + gBall.r;
                float halfH  = b.h * 0.5f + gBall.r;
                float overX  = halfW - fabsf(gBall.x - (b.x + b.w * 0.5f));
                float overY  = halfH - fabsf(gBall.y - (b.y + b.h * 0.5f));

                if (overX < overY)
                    gBall.vx = -gBall.vx;
                else
                    gBall.vy = -gBall.vy;

                // Only destroy one brick per frame to avoid tunnelling aliasing
                break;
            }
        }

        // --- Win check ---
        if (bricksRemaining == 0) {
            gState = WIN;
        }
    }

    glutPostRedisplay();
    glutTimerFunc(1000 / TARGET_FPS, update, 0);
}

// ---- keyboard ------------------------------------------------------
static void keyDown(unsigned char key, int /*x*/, int /*y*/)
{
    switch (key) {
        case 'a': case 'A': gLeft  = true;  break;
        case 'd': case 'D': gRight = true;  break;
        case 'r': case 'R':
            if (gState == GAME_OVER || gState == WIN) initGame();
            break;
        case 27: exit(0);  // ESC
    }
}

static void keyUp(unsigned char key, int /*x*/, int /*y*/)
{
    switch (key) {
        case 'a': case 'A': gLeft  = false; break;
        case 'd': case 'D': gRight = false; break;
    }
}

static void specialDown(int key, int /*x*/, int /*y*/)
{
    if (key == GLUT_KEY_LEFT)  gLeft  = true;
    if (key == GLUT_KEY_RIGHT) gRight = true;
}

static void specialUp(int key, int /*x*/, int /*y*/)
{
    if (key == GLUT_KEY_LEFT)  gLeft  = false;
    if (key == GLUT_KEY_RIGHT) gRight = false;
}

// ---- mouse ---------------------------------------------------------
static void mouseClick(int button, int state, int /*x*/, int /*y*/)
{
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
        if (gState == WAITING) gState = RUNNING;
}

// ---- reshape -------------------------------------------------------
static void reshape(int w, int h)
{
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// ------------------------------------------------------------------
// Entry point
// ------------------------------------------------------------------
int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIN_W, WIN_H);
    glutInitWindowPosition(150, 80);
    glutCreateWindow("Brick Breaker");

    glClearColor(0.06f, 0.06f, 0.10f, 1.0f);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouseClick);

    initGame();
    glutTimerFunc(1000 / TARGET_FPS, update, 0);

    glutMainLoop();
    return 0;
}
