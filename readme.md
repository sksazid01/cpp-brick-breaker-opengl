# 🎮 Brick Breaker – OpenGL / GLUT (C++)

## 📺 YouTube Demo

👉 Click the thumbnail below to watch the gameplay demo:

[![Watch the demo](https://img.youtube.com/vi/131ItZBwQIM/maxresdefault.jpg)](https://youtu.be/131ItZBwQIM)

---

A classic **Brick Breaker** (Breakout-style) arcade game built using **C++ and OpenGL (GLUT)**.

This project demonstrates 2D game development concepts such as:
- Real-time rendering with OpenGL
- Collision detection (ball vs paddle / bricks / walls)
- Game states (Start, Running, Game Over, Win)
- Basic physics & vector normalization
- Keyboard and mouse input handling

---

## 🕹️ Gameplay

- Control the paddle at the bottom of the screen.
- Bounce the ball to break all bricks.
- Don’t let the ball fall below the screen!
- Destroy all bricks to win.

---

## 📸 Screenshots

[![Gameplay Screenshot](game.png)](https://youtu.be/131ItZBwQIM)

---

## 🎯 Features

✅ Smooth 60 FPS gameplay  
✅ Paddle deflection based on hit position  
✅ Brick collision with proper bounce axis detection  
✅ Score system  
✅ Game Over and Win screens  
✅ Restart functionality  
✅ Clean and structured OpenGL rendering  

---

## 🖥️ Controls

| Key | Action |
|------|--------|
| **A** / **Left Arrow** | Move paddle left |
| **D** / **Right Arrow** | Move paddle right |
| **Mouse Click** | Start game |
| **R** | Restart after Game Over / Win |
| **ESC** | Exit game |

---

## 🛠️ Requirements

- C++ Compiler (g++)
- OpenGL
- GLU
- GLUT (FreeGLUT recommended)

### Install on Linux (Ubuntu/Debian)

```bash
sudo apt update
sudo apt install freeglut3-dev
```

---

## ▶️ Compile & Run (Linux)

```bash
g++ main.cpp -lGL -lGLU -lglut -o game
./game
```

---

## 🧠 Game Architecture

### Game States
- `WAITING`
- `RUNNING`
- `GAME_OVER`
- `WIN`

### Core Components
- `Ball`
- `Paddle`
- `Brick`
- Fixed timestep update loop (60 FPS)
- Axis-aligned bounding box collision detection
- Circle vs rectangle collision logic

---


## 🚀 Future Improvements

- Sound effects
- Power-ups (multi-ball, speed boost, etc.)
- Increasing difficulty levels
- Particle effects
- Mobile port
- High score saving

---

## 📜 License

This project is open-source and free to use for learning purposes.

---
