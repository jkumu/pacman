// main.cpp
// Pac-Min — dots(+1), apples(+5), 3 lives, right-click menu.
// Enemies are rendered as FROGS and spawn only on safe corridor tiles.

#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>
#include <ctime>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <random>

const int WINDOW_W = 640;
const int WINDOW_H = 720;
const int GRID_ROWS = 21;
const int GRID_COLS = 19;
const int CELL = 28;
const int TOP_MARGIN = 80;

enum CellType { EMPTY=0, WALL=1, DOT=2, APPLE=3 };

int maze[GRID_ROWS][GRID_COLS] = {
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,2,2,2,2,2,1,2,2,2,2,2,1,2,2,2,2,2,1},
    {1,2,1,1,1,2,1,2,1,1,1,2,1,2,1,1,1,2,1},
    {1,2,2,2,2,2,2,2,2,1,2,2,2,2,2,2,2,2,1},
    {1,2,1,1,1,2,1,1,2,1,2,1,1,2,1,1,1,2,1},
    {1,2,2,2,2,2,1,2,2,2,2,2,1,2,2,2,2,2,1},
    {1,1,1,1,1,2,1,2,1,1,1,2,1,2,1,1,1,1,1},
    {1,2,2,2,2,2,2,2,1,0,1,2,2,2,2,2,2,2,1}, // center EMPTY
    {1,2,1,1,1,2,1,1,1,1,1,1,1,2,1,1,1,2,1},
    {1,2,2,2,1,2,2,2,2,2,2,2,2,2,1,2,2,2,1},
    {1,2,1,1,1,2,1,1,2,1,2,1,1,2,1,1,1,2,1},
    {1,2,2,2,2,2,1,2,2,1,2,2,1,2,2,2,2,2,1},
    {1,1,1,1,1,2,1,2,1,1,1,2,1,2,1,1,1,1,1},
    {1,2,2,2,2,2,2,2,2,1,2,2,2,2,2,2,2,2,1},
    {1,2,1,1,1,2,1,2,1,1,1,2,1,2,1,1,1,2,1},
    {1,2,2,2,2,2,1,2,2,2,2,2,1,2,2,2,2,2,1},
    {1,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,1},
    {1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1},
    {1,2,1,1,1,2,1,1,1,1,1,1,1,2,1,1,1,2,1},
    {1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

struct Entity {
    float x,y;  // pixel center
    int r,c;    // grid cell
    int dir;    // 0=UP,1=RIGHT,2=DOWN,3=LEFT,-1=none
    float speed, radius;
    float color[3];
};

Entity pacman;
std::vector<Entity> ghosts; // frogs

int score=0, lives=3;
bool paused=false, inMenu=true, gameOver=false, levelWon=false;
int collectiblesLeft=0;           // dots + apples
time_t startTime;
float ghostBaseSpeed = 45.0f;     // px/s (slightly higher for smoother movement)

// ---------- helpers ----------
inline float gridToX(int c){ return c*CELL + CELL/2; }
inline float gridToY(int r){ return TOP_MARGIN + r*CELL + CELL/2; }

inline bool inBounds(int r,int c){ return r>=0 && r<GRID_ROWS && c>=0 && c<GRID_COLS; }
inline bool isWallCell(int r,int c){
    if(!inBounds(r,c)) return true;
    return maze[r][c]==WALL;
}
inline bool canMoveFrom(int r,int c,int dir){
    int rr = r + (dir==0?+1:(dir==2?-1:0));
    int cc = c + (dir==1?+1:(dir==3?-1:0));
    return !isWallCell(rr,cc);
}
int openDegree(int r,int c){
    if(isWallCell(r,c)) return 0;
    int d=0; for(int k=0;k<4;k++) if(canMoveFrom(r,c,k)) d++;
    return d;
}

// safe spawn candidates: corridors (>=2 exits), not in center block
std::vector<std::pair<int,int>> spawnCandidates(){
    std::vector<std::pair<int,int>> v;
    auto inCenterBlock = [&](int r,int c){
        return (r>=8 && r<=10 && c>=8 && c<=10);
    };
    for(int r=0;r<GRID_ROWS;r++)
        for(int c=0;c<GRID_COLS;c++){
            if(isWallCell(r,c)) continue;
            if(inCenterBlock(r,c)) continue;
            if(openDegree(r,c)>=2) v.emplace_back(r,c);
        }
    return v;
}
int pickValidDir(int r,int c){
    std::vector<int> dirs;
    for(int d=0; d<4; ++d) if(canMoveFrom(r,c,d)) dirs.push_back(d);
    return dirs.empty()?1:dirs[rand()%dirs.size()];
}

void drawText(float x,float y,const std::string& s){
    glRasterPos2f(x,y);
    for(char ch: s) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, ch);
}
void drawCircle(float cx,float cy,float r){
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx,cy);
    const int n=36;
    for(int i=0;i<=n;i++){
        float a = (2.0f*3.1415926f*i)/n;
        glVertex2f(cx + std::cos(a)*r, cy + std::sin(a)*r);
    }
    glEnd();
}
void drawApple(float cx,float cy,float r){
    glColor3f(0.95f,0.15f,0.15f);
    drawCircle(cx, cy, r);
    glColor3f(0.2f,0.7f,0.2f);
    glBegin(GL_QUADS);
      glVertex2f(cx-1, cy+r*0.6f); glVertex2f(cx+1, cy+r*0.6f);
      glVertex2f(cx+1, cy+r*1.2f); glVertex2f(cx-1, cy+r*1.2f);
    glEnd();
    glBegin(GL_TRIANGLES);
      glVertex2f(cx+2, cy+r*1.0f);
      glVertex2f(cx+8, cy+r*1.2f);
      glVertex2f(cx+3, cy+r*1.6f);
    glEnd();
}

// ====== Frog renderer ======
void drawFrogFace(float cx, float cy, float r) {
    glColor3f(0.2f, 0.8f, 0.2f);
    drawCircle(cx, cy, r);

    float eyeOffsetX = r * 0.4f;
    float eyeOffsetY = r * 0.5f;

    glColor3f(1, 1, 1);
    drawCircle(cx - eyeOffsetX, cy + eyeOffsetY, r * 0.25f);
    drawCircle(cx + eyeOffsetX, cy + eyeOffsetY, r * 0.25f);

    glColor3f(0, 0, 0);
    drawCircle(cx - eyeOffsetX, cy + eyeOffsetY, r * 0.12f);
    drawCircle(cx + eyeOffsetX, cy + eyeOffsetY, r * 0.12f);

    glLineWidth(2.0f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 20; i++) {
        float a = 3.1415926f * (i / 20.0f);
        glVertex2f(cx + std::cos(a) * r * 0.6f, cy - std::sin(a) * r * 0.5f);
    }
    glEnd();
    glLineWidth(1.0f);
}

// ---------- Reset / setup ----------
void sprinkleApples(std::mt19937& rng){
    std::vector<std::pair<int,int>> dots;
    for(int r=0;r<GRID_ROWS;r++)
      for(int c=0;c<GRID_COLS;c++)
        if(maze[r][c]==DOT) dots.emplace_back(r,c);

    std::shuffle(dots.begin(), dots.end(), rng);
    int placed = 0;
    for(auto [r,c] : dots){
        if(std::abs(r-9)<=1 && std::abs(c-9)<=1) continue;
        maze[r][c] = APPLE;
        placed++;
        if(placed==5) break;
    }
}

void resetLevel(bool freshDots=true){
    score = 0; lives = 3;
    gameOver=false; levelWon=false; paused=false; inMenu=true;
    startTime=time(nullptr);

    std::random_device rd; std::mt19937 rng(rd());
    // revert previous apples to dots then re-sprinkle
    for(int r=0;r<GRID_ROWS;r++)
      for(int c=0;c<GRID_COLS;c++)
        if(maze[r][c]==APPLE) maze[r][c]=DOT;
    sprinkleApples(rng);

    collectiblesLeft = 0;
    for(int r=0;r<GRID_ROWS;r++)
      for(int c=0;c<GRID_COLS;c++)
        if(maze[r][c]==DOT || maze[r][c]==APPLE) collectiblesLeft++;

    // pacman
    pacman.r=17; pacman.c=9;
    pacman.x=gridToX(pacman.c); pacman.y=gridToY(pacman.r);
    pacman.dir=-1; pacman.speed=80.0f; pacman.radius=CELL*0.40f;

    // frogs: spawn on safe corridor tiles, away from center block
    ghosts.clear();
    std::vector<std::pair<int,int>> cand = spawnCandidates();
    std::shuffle(cand.begin(), cand.end(), rng);

    int FROG_COUNT = 4; // change to 6 if you want six frogs
    for(int i=0; i<FROG_COUNT && i<(int)cand.size(); ++i){
        auto [rr,cc] = cand[i];
        Entity g;
        g.r=rr; g.c=cc;
        g.x=gridToX(cc); g.y=gridToY(rr);
        g.dir=pickValidDir(rr,cc); g.speed=ghostBaseSpeed; g.radius=CELL*0.34f;
        g.color[0]=0.2f; g.color[1]=0.8f; g.color[2]=0.2f;
        ghosts.push_back(g);
    }
}

// ---------- Rendering ----------
void drawPacmanWithMouth(float cx,float cy,float radius,int dir,int ticks){
    glColor3f(1,1,0);
    float mouth = 0.35f + 0.12f * std::fabs(std::sin(ticks*0.25f));
    float center = 0.0f;
    if     (dir==1) center = 0.0f;                // RIGHT
    else if(dir==0) center = 0.5f*3.1415926f;     // UP
    else if(dir==3) center = 3.1415926f;          // LEFT
    else if(dir==2) center = 1.5f*3.1415926f;     // DOWN
    float start = center + mouth;
    float end   = center - mouth;
    if(end <= start) end += 2.0f*3.1415926f;

    glBegin(GL_TRIANGLE_FAN);
      glVertex2f(cx,cy);
      const int steps=60;
      for(int i=0;i<=steps;i++){
          float t = start + (end-start)*(float(i)/steps);
          glVertex2f(cx + radius*std::cos(t), cy + radius*std::sin(t));
      }
    glEnd();
}

void drawScene(){
    glClear(GL_COLOR_BUFFER_BIT);

    // background
    glColor3f(0,0,0.1f);
    glBegin(GL_QUADS);
      glVertex2f(0,0); glVertex2f(WINDOW_W,0); glVertex2f(WINDOW_W,WINDOW_H); glVertex2f(0,WINDOW_H);
    glEnd();

    // HUD bar
    glColor3f(0.1f,0.1f,0.1f);
    glBegin(GL_QUADS);
      glVertex2f(0,0); glVertex2f(WINDOW_W,0); glVertex2f(WINDOW_W,TOP_MARGIN); glVertex2f(0,TOP_MARGIN);
    glEnd();

    // HUD text
    glColor3f(1,1,1);
    int elapsed = (int)difftime(time(nullptr), startTime);
    drawText(10,  TOP_MARGIN/2 - 6, "Score: " + std::to_string(score));
    drawText(160, TOP_MARGIN/2 - 6, "Lives: " + std::to_string(lives));
    drawText(300, TOP_MARGIN/2 - 6, "Time: "  + std::to_string(elapsed) + "s");
    if(paused) drawText(420, TOP_MARGIN/2 - 6, "[PAUSED]");

    // Maze + collectibles
    for(int r=0;r<GRID_ROWS;r++){
        for(int c=0;c<GRID_COLS;c++){
            int cell = maze[r][c];
            float x=c*CELL, y=TOP_MARGIN + r*CELL;
            if(cell==WALL){
                glColor3f(0.02f,0.02f,0.6f);
                glBegin(GL_QUADS);
                  glVertex2f(x,y); glVertex2f(x+CELL,y); glVertex2f(x+CELL,y+CELL); glVertex2f(x,y+CELL);
                glEnd();
            } else if(cell==DOT){
                glColor3f(1.0f,0.15f,0.15f);
                drawCircle(gridToX(c), gridToY(r), CELL*0.10f);
            } else if(cell==APPLE){
                drawApple(gridToX(c), gridToY(r), CELL*0.14f);
            }
        }
    }

    // Pac-Man
    drawPacmanWithMouth(pacman.x, pacman.y, pacman.radius, (pacman.dir<0?1:pacman.dir), glutGet(GLUT_ELAPSED_TIME)/16);

    // draw frogs
    for (auto &g : ghosts) drawFrogFace(g.x, g.y, g.radius);

    // overlays
    if(inMenu){
        glColor3f(1,1,1);
        drawText(WINDOW_W/2 - 60, WINDOW_H/2 + 100, "PAC-MIN (Simple)");
        drawText(WINDOW_W/2 - 140, WINDOW_H/2 + 60,  "Press S to Start  |  Right-click for Menu");
        drawText(WINDOW_W/2 - 80,  WINDOW_H/2 - 30,  "Q: Quit  |  R: Reset");
    }
    if(gameOver){
        glColor3f(1,0.3f,0.3f);
        drawText(WINDOW_W/2 - 60, WINDOW_H/2, "GAME OVER");
        drawText(WINDOW_W/2 - 120, WINDOW_H/2 - 30, "Press R to Return to Menu");
    }
    if(levelWon){
        glColor3f(0.3f,1,0.3f);
        drawText(WINDOW_W/2 - 60, WINDOW_H/2, "YOU WIN!");
        drawText(WINDOW_W/2 - 120, WINDOW_H/2 - 30, "Press R to Return to Menu");
    }

    glutSwapBuffers();
}

// ---------- Logic ----------
void moveEntity(Entity& e, float dt){
    float move = e.speed * dt;
    float nx=e.x, ny=e.y;
    if(e.dir==0) ny += move;   // up
    if(e.dir==1) nx += move;   // right
    if(e.dir==2) ny -= move;   // down
    if(e.dir==3) nx -= move;   // left

    int newc = (int)(nx / CELL);
    int newr = (int)((ny - TOP_MARGIN) / CELL);
    newr = std::max(0,std::min(GRID_ROWS-1,newr));
    newc = std::max(0,std::min(GRID_COLS-1,newc));

    if(!isWallCell(newr,newc)){
        e.x = nx; e.y = ny; e.r=newr; e.c=newc;
    } else {
        e.x = gridToX(e.c);
        e.y = gridToY(e.r);
    }
}

void consumeAtPacman(){
    int r=pacman.r, c=pacman.c;
    if(r<0||r>=GRID_ROWS||c<0||c>=GRID_COLS) return;
    if(maze[r][c]==DOT){ score += 1; maze[r][c]=EMPTY; collectiblesLeft--; }
    else if(maze[r][c]==APPLE){ score += 5; maze[r][c]=EMPTY; collectiblesLeft--; }
    if(collectiblesLeft<=0){ levelWon=true; paused=true; }
}

float distSq(const Entity&a,const Entity&b){
    float dx=a.x-b.x, dy=a.y-b.y; return dx*dx+dy*dy;
}

void updateGhost(Entity& g, float dt){
    // Slight ramp over time for tension
    int elapsed = (int)difftime(time(nullptr), startTime);
    g.speed = ghostBaseSpeed + elapsed * 0.8f;

    // If current direction is blocked, immediately choose a passable one
    if(!canMoveFrom(g.r, g.c, g.dir)){
        std::vector<int> opts;
        for(int d=0; d<4; ++d) if(canMoveFrom(g.r,g.c,d)) opts.push_back(d);
        if(!opts.empty()) g.dir = opts[rand()%opts.size()];
    }

    int rPrev=g.r, cPrev=g.c;
    moveEntity(g, dt);

    // If we didn't change cells, pick a new direction (prefer one that reduces distance)
    if(rPrev==g.r && cPrev==g.c){
        std::vector<int> opts;
        static int dr[4]={+1,0,-1,0};
        static int dc[4]={0,+1,0,-1};
        for(int d=0; d<4; ++d){
            int rr = g.r + dr[d], cc = g.c + dc[d];
            if(!isWallCell(rr,cc)) opts.push_back(d);
        }
        if(!opts.empty()){
            if(distSq(g,pacman) < (CELL*6)*(CELL*6)){
                int best=opts[0]; float bestd=1e9f;
                for(int d:opts){
                    int rr=g.r + dr[d], cc=g.c + dc[d];
                    float tx=gridToX(cc), ty=gridToY(rr);
                    float dd=(tx-pacman.x)*(tx-pacman.x)+(ty-pacman.y)*(ty-pacman.y);
                    if(dd<bestd){ bestd=dd; best=d; }
                }
                g.dir = best;
            } else {
                g.dir = opts[rand()%opts.size()];
            }
        }
    }
}

void respawn(){
    // Reset Pac-Man
    pacman.r=17; pacman.c=9; pacman.x=gridToX(pacman.c); pacman.y=gridToY(pacman.r); pacman.dir=-1;

    // Reposition frogs on safe tiles again with valid directions
    auto cand = spawnCandidates();
    if(cand.empty()) return;
    std::random_device rd; std::mt19937 rng(rd());
    std::shuffle(cand.begin(), cand.end(), rng);

    for(size_t i=0;i<ghosts.size();++i){
        auto [rr,cc] = cand[i % cand.size()];
        ghosts[i].r=rr; ghosts[i].c=cc;
        ghosts[i].x=gridToX(cc); ghosts[i].y=gridToY(rr);
        ghosts[i].dir=pickValidDir(rr,cc);
    }
}

void checkCollisions(){
    for(auto &g:ghosts){
        if(std::sqrt(distSq(pacman,g)) < (pacman.radius + g.radius)*0.7f){
            lives--;
            if(lives<=0){ gameOver=true; paused=true; }
            respawn();
            break;
        }
    }
}

// ---------- GLUT callbacks ----------
void timerFunc(int){
    static int last=glutGet(GLUT_ELAPSED_TIME);
    int now=glutGet(GLUT_ELAPSED_TIME);
    float dt=(now-last)/1000.0f; last=now;

    if(!paused && !inMenu && !gameOver && !levelWon){
        moveEntity(pacman, dt);
        consumeAtPacman();
        for(auto &g:ghosts) updateGhost(g, dt);
        checkCollisions();
    }
    glutPostRedisplay();
    glutTimerFunc(16, timerFunc, 0);
}

void keyboard(unsigned char key,int,int){
    if(key=='q'||key=='Q') std::exit(0);
    if(inMenu){
        if(key=='s'||key=='S'){
            inMenu=false; paused=false; startTime=time(nullptr);
            if(pacman.dir<0) pacman.dir=1;
        }
    }else{
        if(key=='p'||key=='P') paused=!paused;
        if(key=='r'||key=='R'){ resetLevel(true); inMenu=true; }
    }
    glutPostRedisplay();
}

void specialKeys(int key,int,int){
    if(inMenu) return;
    if(key==GLUT_KEY_UP)    pacman.dir=0;
    if(key==GLUT_KEY_RIGHT) pacman.dir=1;
    if(key==GLUT_KEY_DOWN)  pacman.dir=2;
    if(key==GLUT_KEY_LEFT)  pacman.dir=3;
    glutPostRedisplay();
}

void reshape(int w,int h){
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluOrtho2D(0,w,0,h); // y-up
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}

// Right-click menu
enum MenuCmd { CMD_LEFT=1, CMD_RIGHT, CMD_UP, CMD_DOWN, CMD_PAUSE, CMD_RESET, CMD_QUIT, CMD_START };
void onMenu(int cmd){
    if(cmd==CMD_QUIT){ std::exit(0); return; }
    if(cmd==CMD_RESET){ resetLevel(true); inMenu=true; return; }
    if(cmd==CMD_PAUSE){ paused=!paused; return; }
    if(cmd==CMD_START){
        if(inMenu){ inMenu=false; paused=false; startTime=time(nullptr); if(pacman.dir<0) pacman.dir=1; }
        return;
    }
    if(inMenu) return;
    if(cmd==CMD_LEFT)  pacman.dir=3;
    if(cmd==CMD_RIGHT) pacman.dir=1;
    if(cmd==CMD_UP)    pacman.dir=0;
    if(cmd==CMD_DOWN)  pacman.dir=2;
}

int main(int argc,char** argv){
    srand((unsigned)time(nullptr));
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutCreateWindow("Pac-Min — Frogs!");
    glClearColor(0,0,0,1);

    resetLevel(true);

    glutDisplayFunc(drawScene);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutTimerFunc(16, timerFunc, 0);

    int menu = glutCreateMenu(onMenu);
    glutAddMenuEntry("Start",         CMD_START);
    glutAddMenuEntry("Move Left",     CMD_LEFT);
    glutAddMenuEntry("Move Right",    CMD_RIGHT);
    glutAddMenuEntry("Move Up",       CMD_UP);
    glutAddMenuEntry("Move Down",     CMD_DOWN);
    glutAddMenuEntry("Pause/Resume",  CMD_PAUSE);
    glutAddMenuEntry("Reset",         CMD_RESET);
    glutAddMenuEntry("Quit",          CMD_QUIT);
    glutAttachMenu(GLUT_RIGHT_BUTTON);

    glutMainLoop();
    return 0;
}
