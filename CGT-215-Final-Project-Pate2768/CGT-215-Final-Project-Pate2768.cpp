// CGT 215 Final Project - Space Invaders
// Shivam Patel
//
// Controls:
//   1 / 2 / 3     pick Easy / Normal / Hard on the title screen
//   Left / Right  move the cannon
//   Space         shoot
//   Enter         go back to the title screen after GAME OVER

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <SFPhysics.h>
#include <iostream>
#include <string>
#include <cmath>

using namespace std;
using namespace sf;
using namespace sfp;

// ------------------------------------------------------------
// Screen layout
// ------------------------------------------------------------
const int SCREEN_W = 672;
const int SCREEN_H = 768;
const float PLAYER_Y = 690;   // center of the cannon
const float GROUND_Y = 712;   // green line under the cannon
const float UFO_Y = 100;
const float SHIELD_Y = 570;   // top of the shields

// ------------------------------------------------------------
// Alien formation
// ------------------------------------------------------------
const int ROWS = 5;
const int COLS = 11;
const int NUM_ALIENS = ROWS * COLS;
const float ALIEN_SPACING_X = 48;
const float ALIEN_SPACING_Y = 48;
const float ALIEN_STEP_X = 6;    // how far the formation steps sideways
const float ALIEN_DROP = 24;     // how far it drops at the screen edge

// The formation starts lower for the first few waves, then repeats
const float WAVE_START_OFFSETS[9] = { 0, 48, 72, 96, 96, 96, 120, 120, 120 };

// ------------------------------------------------------------
// Shields (each shield is a grid of small blocks)
// ------------------------------------------------------------
const int NUM_SHIELDS = 4;
const int SHIELD_ROWS = 8;
const int SHIELD_COLS = 11;
const float BLOCK_SIZE = 6;
const string SHIELD_SHAPE[SHIELD_ROWS] = {
    "..XXXXXXX..",
    ".XXXXXXXXX.",
    "XXXXXXXXXXX",
    "XXXXXXXXXXX",
    "XXXXXXXXXXX",
    "XXXXXXXXXXX",
    "XXX.....XXX",
    "XX.......XX",
};
const int MAX_BLOCKS = NUM_SHIELDS * SHIELD_ROWS * SHIELD_COLS;

// ------------------------------------------------------------
// Alien bombs: three types, at most one of each on screen
// ------------------------------------------------------------
const int ROLLING = 0;
const int PLUNGER = 1;
const int SQUIGGLY = 2;
const int NUM_BOMBS = 3;

// Columns (0-10) that plunger and squiggly shots come from, in order
const int PLUNGER_COLUMNS[16] = { 0, 6, 0, 0, 0, 3, 10, 0, 5, 2, 0, 0, 10, 8, 1, 7 };
const int SQUIGGLY_COLUMNS[15] = { 10, 0, 5, 2, 0, 0, 10, 8, 1, 7, 1, 10, 3, 6, 9 };

// UFO points depend on how many shots were fired this wave
const int UFO_POINTS[15] = { 100, 50, 50, 100, 150, 100, 100, 50, 300, 100, 100, 100, 50, 150, 100 };

// ------------------------------------------------------------
// Speeds and timers (speeds are in pixels per millisecond)
// ------------------------------------------------------------
const float PLAYER_SPEED = 0.2f;
const float SHOT_SPEED = 0.6f;
const float UFO_SPEED = 0.12f;
const int UFO_INTERVAL = 25000;     // a UFO about every 25 seconds
const int DEATH_TIME = 2000;        // cannon explosion lasts 2 seconds
const int WAVE_PAUSE = 2000;        // pause between waves
const int EXTRA_LIFE_SCORE = 1500;

// ------------------------------------------------------------
// Difficulty settings (the additional feature)
// ------------------------------------------------------------
struct Difficulty {
    string name;
    int startLives;
    float alienSpeed;   // higher = formation steps sideways more often
    float bombSpeed;    // how fast bombs fall
    int bombInterval;   // milliseconds between alien shots
};

const Difficulty EASY = { "EASY", 5, 0.7f, 0.15f, 1600 };
const Difficulty NORMAL = { "NORMAL", 3, 1.0f, 0.25f, 1000 };
const Difficulty HARD = { "HARD", 2, 1.5f, 0.35f, 600 };

// ------------------------------------------------------------
// Game objects
// ------------------------------------------------------------
World world(Vector2f(0, 0));   // no gravity in space

PhysicsRectangle player;
PhysicsRectangle playerShot;
PhysicsRectangle aliens[NUM_ALIENS];
PhysicsRectangle bombs[NUM_BOMBS];
PhysicsRectangle ufo;
PhysicsRectangle shieldBlocks[MAX_BLOCKS];
int numBlocks = 0;

bool alienAlive[NUM_ALIENS];
int alienPoints[NUM_ALIENS];
bool blockAlive[MAX_BLOCKS];
bool shotActive = false;
bool bombActive[NUM_BOMBS];
bool ufoActive = false;

// ------------------------------------------------------------
// Sound effects (files are in the sounds folder)
// ------------------------------------------------------------
SoundBuffer shootBuffer, alienKilledBuffer, explosionBuffer;
SoundBuffer ufoFlyingBuffer, ufoHitBuffer, extraLifeBuffer;
Sound shootSound, alienKilledSound, explosionSound;
Sound ufoFlyingSound, ufoHitSound, extraLifeSound;

// ------------------------------------------------------------
// Game state
// ------------------------------------------------------------
enum GameState { MENU, PLAYING, GAME_OVER };
GameState state = MENU;
Difficulty difficulty = NORMAL;

int score = 0;
int highScore = 0;
int lives = 0;
int wave = 1;
bool extraLifeGiven = false;
int shotsFired = 0;          // shots fired this wave

int alienDirection = 1;      // 1 = right, -1 = left
int alienStepTimer = 0;
int bombTimer = 0;
int nextBombType = 0;
int plungerIndex = 0;
int squigglyIndex = 0;
int ufoTimer = 0;

bool playerDying = false;
int deathTimer = 0;
int waveTimer = 0;           // counts down during the pause between waves

// ------------------------------------------------------------
// Small helpers
// ------------------------------------------------------------

// True if this collision is between something and the given body
bool involves(PhysicsBodyCollisionResult& result, PhysicsBody& body) {
    return &result.object1 == &body || &result.object2 == &body;
}

// Loads a sound file and connects it to a Sound player
void loadSound(SoundBuffer& buffer, Sound& sound, string file) {
    if (!buffer.loadFromFile(file)) {
        cout << "Could not load " << file << endl;
        return;
    }
    sound.setBuffer(buffer);
}

void loadAllSounds() {
    loadSound(shootBuffer, shootSound, "sounds/shoot.wav");
    loadSound(alienKilledBuffer, alienKilledSound, "sounds/invaderkilled.wav");
    loadSound(explosionBuffer, explosionSound, "sounds/explosion.wav");
    loadSound(ufoFlyingBuffer, ufoFlyingSound, "sounds/ufo_highpitch.wav");
    loadSound(ufoHitBuffer, ufoHitSound, "sounds/ufo_lowpitch.wav");
    loadSound(extraLifeBuffer, extraLifeSound, "sounds/extra_life.wav");
    ufoFlyingSound.setLoop(true);   // keeps playing while the UFO is on screen
    ufoFlyingSound.setVolume(50);   // this file is much louder than the others (100 = full volume)
}

// Moves an unused object off screen so it can't hit anything
void park(PhysicsRectangle& object, Vector2f spot) {
    object.setCenter(spot);
    object.setVelocity(Vector2f(0, 0));
}

int countAliveAliens() {
    int count = 0;
    for (int i = 0; i < NUM_ALIENS; i++) {
        if (alienAlive[i]) {
            count++;
        }
    }
    return count;
}

void addScore(int points) {
    score += points;
    if (!extraLifeGiven && score >= EXTRA_LIFE_SCORE) {
        extraLifeGiven = true;
        lives++;
        extraLifeSound.play();
    }
}

void killAlien(int i) {
    alienAlive[i] = false;
    world.RemovePhysicsBody(aliens[i]);
    addScore(alienPoints[i]);
    alienKilledSound.play();
}

void destroyBlock(int b) {
    blockAlive[b] = false;
    world.RemovePhysicsBody(shieldBlocks[b]);
}

void clearShotsAndUfo() {
    shotActive = false;
    ufoActive = false;
    for (int k = 0; k < NUM_BOMBS; k++) {
        bombActive[k] = false;
    }
}

void gameOver() {
    state = GAME_OVER;
    clearShotsAndUfo();
    if (score > highScore) {
        highScore = score;
    }
}

void killPlayer() {
    playerDying = true;
    deathTimer = DEATH_TIME;
    lives--;
    player.setFillColor(Color::Red);   // red = exploding
    for (int k = 0; k < NUM_BOMBS; k++) {
        bombActive[k] = false;
    }
    explosionSound.play();
}

// ------------------------------------------------------------
// Collision callbacks
// ------------------------------------------------------------

void playerShotHit(PhysicsBodyCollisionResult& result) {
    if (!shotActive) {
        return;
    }

    for (int i = 0; i < NUM_ALIENS; i++) {
        if (alienAlive[i] && involves(result, aliens[i])) {
            killAlien(i);
            shotActive = false;
            return;
        }
    }

    if (ufoActive && involves(result, ufo)) {
        addScore(UFO_POINTS[shotsFired % 15]);
        ufoActive = false;
        shotActive = false;
        ufoHitSound.play();
        return;
    }

    for (int b = 0; b < numBlocks; b++) {
        if (blockAlive[b] && involves(result, shieldBlocks[b])) {
            destroyBlock(b);
            shotActive = false;
            return;
        }
    }

    // The player's shot and an alien bomb can cancel each other out
    for (int k = 0; k < NUM_BOMBS; k++) {
        if (bombActive[k] && involves(result, bombs[k])) {
            bombActive[k] = false;
            shotActive = false;
            return;
        }
    }
}

void bombHit(int k, PhysicsBodyCollisionResult& result) {
    if (!bombActive[k]) {
        return;
    }

    if (!playerDying && involves(result, player)) {
        bombActive[k] = false;
        killPlayer();
        return;
    }

    for (int b = 0; b < numBlocks; b++) {
        if (blockAlive[b] && involves(result, shieldBlocks[b])) {
            destroyBlock(b);
            bombActive[k] = false;
            return;
        }
    }
}

// ------------------------------------------------------------
// Setup
// ------------------------------------------------------------

void setupObjects() {
    player.setSize(Vector2f(39, 24));
    player.setFillColor(Color::Green);
    player.setStatic(true);
    world.AddPhysicsBody(player);

    playerShot.setSize(Vector2f(3, 12));
    playerShot.setFillColor(Color::White);
    playerShot.onCollision = playerShotHit;
    world.AddPhysicsBody(playerShot);

    Color bombColors[NUM_BOMBS] = { Color::White, Color(255, 160, 0), Color(255, 80, 200) };
    for (int k = 0; k < NUM_BOMBS; k++) {
        bombs[k].setSize(Vector2f(6, 18));
        bombs[k].setFillColor(bombColors[k]);
        bombs[k].onCollision = [k](PhysicsBodyCollisionResult& result) {
            bombHit(k, result);
        };
        world.AddPhysicsBody(bombs[k]);
    }

    ufo.setSize(Vector2f(48, 21));
    ufo.setFillColor(Color::Red);
    world.AddPhysicsBody(ufo);

    // Build the shield blocks from SHIELD_SHAPE. They get added to the
    // world in startWave().
    for (int s = 0; s < NUM_SHIELDS; s++) {
        float left = 99.0f + s * 135;
        for (int r = 0; r < SHIELD_ROWS; r++) {
            for (int c = 0; c < SHIELD_COLS; c++) {
                if (SHIELD_SHAPE[r][c] == 'X') {
                    PhysicsRectangle& block = shieldBlocks[numBlocks];
                    block.setSize(Vector2f(BLOCK_SIZE, BLOCK_SIZE));
                    block.setFillColor(Color::Green);
                    block.setStatic(true);
                    block.setCenter(Vector2f(left + c * BLOCK_SIZE + BLOCK_SIZE / 2,
                                             SHIELD_Y + r * BLOCK_SIZE + BLOCK_SIZE / 2));
                    blockAlive[numBlocks] = false;
                    numBlocks++;
                }
            }
        }
    }

    for (int i = 0; i < NUM_ALIENS; i++) {
        alienAlive[i] = false;
        aliens[i].setStatic(true);
    }
}

// Puts all 55 aliens back in formation and repairs the shields
void startWave() {
    float topY = 160 + WAVE_START_OFFSETS[(wave - 1) % 9];
    float leftX = SCREEN_W / 2 - (COLS - 1) * ALIEN_SPACING_X / 2;

    for (int row = 0; row < ROWS; row++) {
        for (int col = 0; col < COLS; col++) {
            int i = row * COLS + col;

            // Top row: squids, middle two: crabs, bottom two: octopuses
            if (row == 0) {
                aliens[i].setSize(Vector2f(24, 24));
                aliens[i].setFillColor(Color::Magenta);
                alienPoints[i] = 30;
            }
            else if (row <= 2) {
                aliens[i].setSize(Vector2f(33, 24));
                aliens[i].setFillColor(Color::Cyan);
                alienPoints[i] = 20;
            }
            else {
                aliens[i].setSize(Vector2f(36, 24));
                aliens[i].setFillColor(Color::Yellow);
                alienPoints[i] = 10;
            }

            aliens[i].setCenter(Vector2f(leftX + col * ALIEN_SPACING_X,
                                         topY + row * ALIEN_SPACING_Y));

            if (!alienAlive[i]) {
                alienAlive[i] = true;
                world.AddPhysicsBody(aliens[i]);
            }
        }
    }

    for (int b = 0; b < numBlocks; b++) {
        if (!blockAlive[b]) {
            blockAlive[b] = true;
            world.AddPhysicsBody(shieldBlocks[b]);
        }
    }

    clearShotsAndUfo();
    shotsFired = 0;
    alienDirection = 1;
    alienStepTimer = 0;
    bombTimer = difficulty.bombInterval;
    nextBombType = ROLLING;
    ufoTimer = UFO_INTERVAL;
}

void startNewGame(Difficulty chosen) {
    difficulty = chosen;
    lives = difficulty.startLives;
    score = 0;
    wave = 1;
    extraLifeGiven = false;
    playerDying = false;
    waveTimer = 0;

    player.setFillColor(Color::Green);
    player.setCenter(Vector2f(50, PLAYER_Y));

    startWave();
    state = PLAYING;
}

// ------------------------------------------------------------
// Player
// ------------------------------------------------------------

void movePlayer(int deltaMS) {
    float x = player.getCenter().x;
    if (Keyboard::isKeyPressed(Keyboard::Left)) {
        x -= PLAYER_SPEED * deltaMS;
    }
    if (Keyboard::isKeyPressed(Keyboard::Right)) {
        x += PLAYER_SPEED * deltaMS;
    }
    if (x < 30) x = 30;
    if (x > SCREEN_W - 30) x = SCREEN_W - 30;
    player.setCenter(Vector2f(x, PLAYER_Y));
}

void firePlayerShot() {
    // Only one shot on screen at a time
    if (shotActive || playerDying || waveTimer > 0) {
        return;
    }
    shotActive = true;
    shotsFired++;
    playerShot.setCenter(Vector2f(player.getCenter().x, PLAYER_Y - 20));
    playerShot.setVelocity(Vector2f(0, -SHOT_SPEED));
    shootSound.play();
}

void updateDeath(int deltaMS) {
    deathTimer -= deltaMS;
    if (deathTimer > 0) {
        return;
    }
    playerDying = false;
    if (lives <= 0) {
        gameOver();
    }
    else {
        // Cannon comes back on the left side
        player.setFillColor(Color::Green);
        player.setCenter(Vector2f(50, PLAYER_Y));
    }
}

// ------------------------------------------------------------
// Aliens
// ------------------------------------------------------------

void moveAliens(int deltaMS) {
    alienStepTimer -= deltaMS;
    if (alienStepTimer > 0) {
        return;
    }

    // Fewer aliens alive = shorter wait between steps = faster
    alienStepTimer = (int)(countAliveAliens() * 16 / difficulty.alienSpeed);

    // Would the next sideways step push any alien past the edge?
    bool hitEdge = false;
    for (int i = 0; i < NUM_ALIENS; i++) {
        if (alienAlive[i]) {
            float halfWidth = aliens[i].getSize().x / 2;
            float nextX = aliens[i].getCenter().x + alienDirection * ALIEN_STEP_X;
            if (nextX - halfWidth < 10 || nextX + halfWidth > SCREEN_W - 10) {
                hitEdge = true;
            }
        }
    }

    Vector2f step;
    if (hitEdge) {
        step = Vector2f(0, ALIEN_DROP);
        alienDirection = -alienDirection;
    }
    else {
        step = Vector2f(alienDirection * ALIEN_STEP_X, 0);
    }

    for (int i = 0; i < NUM_ALIENS; i++) {
        aliens[i].setCenter(aliens[i].getCenter() + step);
    }
}

// Returns the lowest living alien in a column, or -1 if the column is empty
int bottomAlienInColumn(int col) {
    for (int row = ROWS - 1; row >= 0; row--) {
        int i = row * COLS + col;
        if (alienAlive[i]) {
            return i;
        }
    }
    return -1;
}

// The column whose aliens are closest to being above the player
int columnAbovePlayer() {
    int bestColumn = -1;
    float bestDistance = 100000;
    for (int i = 0; i < NUM_ALIENS; i++) {
        if (alienAlive[i]) {
            float distance = abs(aliens[i].getCenter().x - player.getCenter().x);
            if (distance < bestDistance) {
                bestDistance = distance;
                bestColumn = i % COLS;
            }
        }
    }
    return bestColumn;
}

void dropBomb(int type, int col) {
    if (col < 0) {
        return;
    }
    int i = bottomAlienInColumn(col);
    if (i == -1) {
        return;
    }
    Vector2f alienPos = aliens[i].getCenter();
    bombs[type].setCenter(Vector2f(alienPos.x, alienPos.y + 24));
    bombs[type].setVelocity(Vector2f(0, difficulty.bombSpeed));
    bombActive[type] = true;
}

void fireBombs(int deltaMS) {
    bombTimer -= deltaMS;
    if (bombTimer > 0) {
        return;
    }
    bombTimer = difficulty.bombInterval;

    // Take turns between the three bomb types
    int type = nextBombType;
    nextBombType = (nextBombType + 1) % NUM_BOMBS;
    if (bombActive[type]) {
        return;
    }

    if (type == ROLLING) {
        dropBomb(ROLLING, columnAbovePlayer());
    }
    else if (type == PLUNGER) {
        dropBomb(PLUNGER, PLUNGER_COLUMNS[plungerIndex]);
        plungerIndex = (plungerIndex + 1) % 16;
    }
    else {
        dropBomb(SQUIGGLY, SQUIGGLY_COLUMNS[squigglyIndex]);
        squigglyIndex = (squigglyIndex + 1) % 15;
    }
}

// Aliens eat through shields they touch, and reaching the cannon's
// row ends the game right away
void checkAliensReachingBottom() {
    for (int i = 0; i < NUM_ALIENS; i++) {
        if (!alienAlive[i]) {
            continue;
        }
        FloatRect alienBox = aliens[i].getGlobalBounds();

        for (int b = 0; b < numBlocks; b++) {
            if (blockAlive[b] && alienBox.intersects(shieldBlocks[b].getGlobalBounds())) {
                destroyBlock(b);
            }
        }

        if (alienBox.top + alienBox.height >= PLAYER_Y - 12) {
            gameOver();
            return;
        }
    }
}

// ------------------------------------------------------------
// UFO
// ------------------------------------------------------------

void updateUfo(int deltaMS) {
    if (ufoActive) {
        float x = ufo.getCenter().x;
        if (x < -40 || x > SCREEN_W + 40) {
            ufoActive = false;   // flew off the screen
        }
        return;
    }

    ufoTimer -= deltaMS;
    if (ufoTimer > 0) {
        return;
    }
    ufoTimer = UFO_INTERVAL;

    if (countAliveAliens() >= 8) {
        ufoActive = true;
        // Even shot count: enters from the left. Odd: from the right.
        if (shotsFired % 2 == 0) {
            ufo.setCenter(Vector2f(-30, UFO_Y));
            ufo.setVelocity(Vector2f(UFO_SPEED, 0));
        }
        else {
            ufo.setCenter(Vector2f(SCREEN_W + 30, UFO_Y));
            ufo.setVelocity(Vector2f(-UFO_SPEED, 0));
        }
        ufoFlyingSound.play();
    }
}

// ------------------------------------------------------------
// Main update
// ------------------------------------------------------------

void removeOffscreenShots() {
    if (shotActive && playerShot.getCenter().y < 50) {
        shotActive = false;
    }
    for (int k = 0; k < NUM_BOMBS; k++) {
        if (bombActive[k] && bombs[k].getCenter().y > GROUND_Y) {
            bombActive[k] = false;
        }
    }
}

void parkUnusedObjects() {
    if (!shotActive) {
        park(playerShot, Vector2f(-100, -100));
    }
    for (int k = 0; k < NUM_BOMBS; k++) {
        if (!bombActive[k]) {
            park(bombs[k], Vector2f(-200.0f - 100 * k, -100));
        }
    }
    if (!ufoActive) {
        park(ufo, Vector2f(-600, -100));
    }
}

void updateGame(int deltaMS) {
    if (waveTimer > 0) {
        // Short pause between waves
        waveTimer -= deltaMS;
        if (waveTimer <= 0) {
            startWave();
        }
    }
    else if (playerDying) {
        // Aliens freeze while the cannon explodes
        updateDeath(deltaMS);
    }
    else {
        movePlayer(deltaMS);
        moveAliens(deltaMS);
        fireBombs(deltaMS);
    }

    updateUfo(deltaMS);
    removeOffscreenShots();
    checkAliensReachingBottom();

    world.UpdatePhysics(deltaMS);
    parkUnusedObjects();

    // The UFO sound stops once the UFO is hit or leaves the screen
    if (!ufoActive) {
        ufoFlyingSound.stop();
    }

    // All aliens destroyed: start the next wave after a pause
    if (state == PLAYING && waveTimer <= 0 && countAliveAliens() == 0) {
        wave++;
        waveTimer = WAVE_PAUSE;
        clearShotsAndUfo();
    }
}

// ------------------------------------------------------------
// Drawing
// ------------------------------------------------------------

void drawText(RenderWindow& window, Font& font, string message, float x, float y,
              int size, Color color, bool centered = false) {
    Text text(message, font, size);
    text.setFillColor(color);
    if (centered) {
        x -= text.getLocalBounds().width / 2;
    }
    text.setPosition(x, y);
    window.draw(text);
}

void drawGame(RenderWindow& window, Font& font) {
    for (int b = 0; b < numBlocks; b++) {
        if (blockAlive[b]) {
            window.draw(shieldBlocks[b]);
        }
    }
    for (int i = 0; i < NUM_ALIENS; i++) {
        if (alienAlive[i]) {
            window.draw(aliens[i]);
        }
    }
    for (int k = 0; k < NUM_BOMBS; k++) {
        if (bombActive[k]) {
            window.draw(bombs[k]);
        }
    }
    if (shotActive) {
        window.draw(playerShot);
    }
    if (ufoActive) {
        window.draw(ufo);
    }
    if (lives > 0 || playerDying) {
        window.draw(player);
    }

    RectangleShape ground(Vector2f(SCREEN_W, 2));
    ground.setPosition(0, GROUND_Y);
    ground.setFillColor(Color::Green);
    window.draw(ground);

    // Score, high score, wave and difficulty along the top
    drawText(window, font, "SCORE  " + to_string(score), 20, 10, 22, Color::White);
    drawText(window, font, "HI-SCORE  " + to_string(highScore), SCREEN_W / 2, 10, 22, Color::White, true);
    drawText(window, font, "WAVE " + to_string(wave), SCREEN_W - 120, 10, 22, Color::White);
    drawText(window, font, difficulty.name, SCREEN_W - 120, 40, 16, Color(180, 180, 180));

    // Lives: a number plus a cannon icon for each spare life
    drawText(window, font, to_string(lives), 20, GROUND_Y + 10, 26, Color::White);
    for (int i = 0; i < lives - 1; i++) {
        RectangleShape icon(Vector2f(39, 24));
        icon.setFillColor(Color::Green);
        icon.setPosition(60.0f + i * 50, GROUND_Y + 16);
        window.draw(icon);
    }

    if (waveTimer > 0) {
        drawText(window, font, "WAVE " + to_string(wave), SCREEN_W / 2, 400, 40, Color::White, true);
    }
}

void drawMenu(RenderWindow& window, Font& font) {
    drawText(window, font, "SPACE INVADERS", SCREEN_W / 2, 120, 56, Color::White, true);
    drawText(window, font, "HI-SCORE  " + to_string(highScore), SCREEN_W / 2, 200, 24, Color::White, true);

    drawText(window, font, "Choose a difficulty:", SCREEN_W / 2, 280, 28, Color::White, true);
    drawText(window, font, "1  -  EASY", SCREEN_W / 2, 330, 28, Color::Green, true);
    drawText(window, font, "2  -  NORMAL", SCREEN_W / 2, 370, 28, Color::Yellow, true);
    drawText(window, font, "3  -  HARD", SCREEN_W / 2, 410, 28, Color::Red, true);

    drawText(window, font, "Magenta = 30 pts    Cyan = 20 pts    Yellow = 10 pts", SCREEN_W / 2, 500, 18, Color::White, true);
    drawText(window, font, "Red UFO = 50 to 300 pts", SCREEN_W / 2, 530, 18, Color::White, true);
    drawText(window, font, "Arrow keys to move, Space to shoot", SCREEN_W / 2, 600, 18, Color(180, 180, 180), true);
}

// ------------------------------------------------------------
// Main
// ------------------------------------------------------------

int main()
{
    RenderWindow window(VideoMode(SCREEN_W, SCREEN_H), "Space Invaders");
    window.setFramerateLimit(60);

    Font font;
    if (!font.loadFromFile("LiberationSans-Regular.ttf")) {
        cout << "Could not load font." << endl;
        return 1;
    }

    loadAllSounds();
    setupObjects();
    parkUnusedObjects();

    Clock clock;
    Time lastTime = clock.getElapsedTime();

    while (window.isOpen()) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
            }
            if (event.type == Event::KeyPressed) {
                if (state == MENU) {
                    if (event.key.code == Keyboard::Num1) startNewGame(EASY);
                    if (event.key.code == Keyboard::Num2) startNewGame(NORMAL);
                    if (event.key.code == Keyboard::Num3) startNewGame(HARD);
                }
                else if (state == PLAYING) {
                    if (event.key.code == Keyboard::Space) firePlayerShot();
                }
                else if (state == GAME_OVER) {
                    if (event.key.code == Keyboard::Enter) state = MENU;
                }
            }
        }

        Time currentTime = clock.getElapsedTime();
        int deltaMS = (currentTime - lastTime).asMilliseconds();
        if (deltaMS > 0) {
            lastTime = currentTime;
            if (deltaMS > 20) {
                deltaMS = 20;   // avoid big jumps (e.g. while dragging the window)
            }
            if (state == PLAYING) {
                updateGame(deltaMS);
            }
        }

        window.clear(Color::Black);
        if (state == MENU) {
            drawMenu(window, font);
        }
        else {
            drawGame(window, font);
            if (state == GAME_OVER) {
                drawText(window, font, "GAME OVER", SCREEN_W / 2, 330, 56, Color::Red, true);
                drawText(window, font, "Press ENTER to return to the menu", SCREEN_W / 2, 410, 22, Color::White, true);
            }
        }
        window.display();
    }

    return 0;
}
