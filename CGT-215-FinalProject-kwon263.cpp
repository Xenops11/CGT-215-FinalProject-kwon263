// CGT-215-FinalProject-kwon263.cpp : This file contains the 'main' function. Program execution begins and ends there.//
#include <iostream>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <SFML/Graphics.hpp>
#include <SFPhysics.h>

using namespace std;
using namespace sf;
using namespace sfp;

// Constants for game balance, timing, and physics
const float PLAYER_SPEED = 0.19f;
const float CLIMB_SPEED = 0.16f;
const float JUMP_VELOCITY = -0.38f;
const float MAX_JUMP_HEIGHT = 38.0f;
const float GRAVITY = 0.0015f;
const float MAX_FALL_SPEED = 0.45f;
const float BARREL_SPEED = 0.18f;
const float BARREL_WALL_BOUNCE_X_SPEED = 0.20f;
const float BARREL_WALL_BOUNCE_VY = -0.14f;
const float BARREL_FALL_GRAVITY = 0.0016f;
const float BARREL_MAX_FALL_SPEED = 0.42f;
const float SCREEN_BOUNCE_LEFT_X = 72.0f;
const float SCREEN_BOUNCE_RIGHT_X = 728.0f;
const long BARREL_SPAWN_INTERVAL = 2500;
const long HAMMER_SPAWN_INTERVAL = 4500;
const int MAX_HAMMERS_NORMAL = 3;
const int MAX_HAMMERS_WITH_HAMMER = 2;
const int HAMMER_BARREL_SCORE = 300;
const int TIME_BONUS_PER_SEC = 50;
const float TIME_LIMIT_SECONDS = 60.0f;

enum class GameState {
    Title,
    Playing,
    Cleared,
    GameOver,
    TimeOut
};

struct Barrel {
    PhysicsCircle* body;
    int dirX;
    float velX;
    float velY;
    bool dropping;
    bool wallBouncing;
    int lastLandedFloorIndex;
    bool active;
};

struct HammerItem {
    RectangleShape shape;
    bool active;
};

void AddPlatform(World& world, vector<PhysicsRectangle*>& platforms, Vector2f size, Vector2f center) {
    PhysicsRectangle* plat = new PhysicsRectangle();
    plat->setSize(size);
    plat->setOrigin(size.x / 2.0f, size.y / 2.0f);
    plat->setCenter(center);
    plat->setStatic(true);
    plat->setFillColor(Color(200, 50, 50));
    world.AddPhysicsBody(*plat);
    platforms.push_back(plat);
}

void AddLadder(vector<RectangleShape>& ladders, Vector2f pos, float height = 104.0f) {
    RectangleShape ladder(Vector2f(30.0f, height));
    ladder.setPosition(pos);
    ladder.setFillColor(Color(100, 200, 255));
    ladders.push_back(ladder);
}

bool CanClimbLadder(PhysicsRectangle& player, const vector<RectangleShape>& ladders, bool upPressed, bool downPressed) {
    FloatRect playerBounds = player.getGlobalBounds();
    FloatRect climbZone(
        playerBounds.left + 2.0f,
        playerBounds.top,
        playerBounds.width - 4.0f,
        playerBounds.height
    );

    for (const RectangleShape& ladder : ladders) {
        FloatRect ladderZone = ladder.getGlobalBounds();
        if (downPressed && !upPressed) {
            ladderZone.top -= 22.0f;
            ladderZone.height += 26.0f;
        }
        else {
            ladderZone.top -= 14.0f;
            ladderZone.height += 22.0f;
        }

        if (climbZone.intersects(ladderZone)) {
            return true;
        }
    }
    return false;
}

bool IsStandingOnPlatform(PhysicsRectangle& player, vector<PhysicsRectangle*>& platforms, bool isJumping) {
    if (isJumping) return false;

    float halfW = player.getSize().x / 2.0f - 2.0f;
    float halfH = player.getSize().y / 2.0f;
    float px = player.getCenter().x;
    float py = player.getCenter().y;
    float playerBottom = py + halfH;

    for (PhysicsRectangle* plat : platforms) {
        float platTop = plat->getCenter().y - (plat->getSize().y / 2.0f);
        float platBottom = plat->getCenter().y + (plat->getSize().y / 2.0f);
        float platLeft = plat->getCenter().x - (plat->getSize().x / 2.0f);
        float platRight = plat->getCenter().x + (plat->getSize().x / 2.0f);

        bool horizontalOverlap = (px + halfW >= platLeft) && (px - halfW <= platRight);
        bool nearTop = (playerBottom >= platTop - 4.0f) && (playerBottom <= platTop + 8.0f) && (py < platBottom);

        if (horizontalOverlap && nearTop) {
            return true;
        }
    }
    return false;
}

void SnapToPlatformTopIfNeeded(PhysicsRectangle& player, vector<PhysicsRectangle*>& platforms) {
    float halfW = player.getSize().x / 2.0f - 2.0f;
    float halfH = player.getSize().y / 2.0f;
    float px = player.getCenter().x;
    float py = player.getCenter().y;
    float playerBottom = py + halfH;

    for (PhysicsRectangle* plat : platforms) {
        float platTop = plat->getCenter().y - (plat->getSize().y / 2.0f);
        float platLeft = plat->getCenter().x - (plat->getSize().x / 2.0f);
        float platRight = plat->getCenter().x + (plat->getSize().x / 2.0f);

        bool horizontalOverlap = (px + halfW >= platLeft) && (px - halfW <= platRight);
        if (horizontalOverlap && playerBottom > platTop && playerBottom <= platTop + 8.0f) {
            player.setCenter(Vector2f(px, platTop - halfH));
            break;
        }
    }
}

void ResolvePlatformOverlapIfNotClimbing(PhysicsRectangle& player, vector<PhysicsRectangle*>& platforms) {
    float halfW = player.getSize().x / 2.0f - 2.0f;
    float halfH = player.getSize().y / 2.0f;
    float px = player.getCenter().x;
    float py = player.getCenter().y;
    float playerTop = py - halfH;
    float playerBottom = py + halfH;

    for (PhysicsRectangle* plat : platforms) {
        float platTop = plat->getCenter().y - (plat->getSize().y / 2.0f);
        float platBottom = plat->getCenter().y + (plat->getSize().y / 2.0f);
        float platLeft = plat->getCenter().x - (plat->getSize().x / 2.0f);
        float platRight = plat->getCenter().x + (plat->getSize().x / 2.0f);

        bool horizontalOverlap = (px + halfW >= platLeft) && (px - halfW <= platRight);
        bool verticalOverlap = (playerBottom > platTop + 1.0f) && (playerTop < platBottom - 1.0f);

        if (horizontalOverlap && verticalOverlap) {
            if (playerBottom - platTop <= (platBottom - platTop) * 0.75f) {
                player.setCenter(Vector2f(px, platTop - halfH));
                player.setVelocity(Vector2f(player.getVelocity().x, 0.0f));
            }
            else {
                player.setCenter(Vector2f(px, platBottom + halfH + 1.0f));
                player.setVelocity(Vector2f(player.getVelocity().x, 0.15f));
            }
            break;
        }
    }
}

bool CheckCircleRectOverlap(Vector2f circleCenter, float radius, FloatRect rect) {
    float closestX = max(rect.left, min(circleCenter.x, rect.left + rect.width));
    float closestY = max(rect.top, min(circleCenter.y, rect.top + rect.height));
    float dx = circleCenter.x - closestX;
    float dy = circleCenter.y - closestY;
    return (dx * dx + dy * dy) <= (radius * radius);
}

int CountActiveHammers(const vector<HammerItem>& hammers) {
    int count = 0;
    for (const HammerItem& h : hammers) {
        if (h.active) {
            ++count;
        }
    }
    return count;
}

bool OverlapsAnyLadder(const FloatRect& hammerRect, vector<RectangleShape>& ladders, float padding = 12.0f) {
    FloatRect expanded(
        hammerRect.left - padding,
        hammerRect.top - padding,
        hammerRect.width + padding * 2.0f,
        hammerRect.height + padding * 2.0f
    );

    for (RectangleShape& ladder : ladders) {
        if (expanded.intersects(ladder.getGlobalBounds())) {
            return true;
        }
    }
    return false;
}

bool OverlapsOtherHammer(const FloatRect& hammerRect, const vector<HammerItem>& hammers, float padding = 16.0f) {
    FloatRect expanded(
        hammerRect.left - padding,
        hammerRect.top - padding,
        hammerRect.width + padding * 2.0f,
        hammerRect.height + padding * 2.0f
    );

    for (const HammerItem& h : hammers) {
        if (h.active && expanded.intersects(h.shape.getGlobalBounds())) {
            return true;
        }
    }
    return false;
}

void SpawnHammerRandomly(
    vector<HammerItem>& hammers,
    vector<PhysicsRectangle*>& platforms,
    vector<RectangleShape>& ladders,
    int maxAllowed
) {
    if (platforms.empty()) return;
    if (CountActiveHammers(hammers) >= maxAllowed) return;

    float highestPlatCenterY = platforms[0]->getCenter().y;
    for (PhysicsRectangle* plat : platforms) {
        if (plat->getCenter().y < highestPlatCenterY) {
            highestPlatCenterY = plat->getCenter().y;
        }
    }

    vector<PhysicsRectangle*> allowedPlatforms;
    for (PhysicsRectangle* plat : platforms) {
        if (plat->getCenter().y > highestPlatCenterY + 1.0f) {
            allowedPlatforms.push_back(plat);
        }
    }

    if (allowedPlatforms.empty()) return;

    const float w = 22.0f;
    const float h = 14.0f;

    Vector2f chosenPos(-1.0f, -1.0f);
    bool foundCleanSpot = false;

    for (int attempt = 0; attempt < 50; ++attempt) {
        int platIndex = rand() % static_cast<int>(allowedPlatforms.size());
        PhysicsRectangle* targetPlat = allowedPlatforms[platIndex];

        float platTop = targetPlat->getCenter().y - (targetPlat->getSize().y / 2.0f);
        float platLeft = targetPlat->getCenter().x - (targetPlat->getSize().x / 2.0f);
        float platRight = targetPlat->getCenter().x + (targetPlat->getSize().x / 2.0f);

        float margin = 30.0f;
        float minX = max(75.0f, platLeft + margin);
        float maxX = min(705.0f, platRight - margin - w);
        if (maxX < minX) {
            minX = targetPlat->getCenter().x - (w / 2.0f);
            maxX = minX;
        }

        float ratioX = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
        float spawnX = (maxX > minX) ? (minX + ratioX * (maxX - minX)) : minX;

        float ratioY = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
        float airOffset = 18.0f + ratioY * 26.0f;
        float spawnY = platTop - h - airOffset;

        FloatRect candidate(spawnX, spawnY, w, h);
        if (!OverlapsAnyLadder(candidate, ladders, 12.0f) && !OverlapsOtherHammer(candidate, hammers, 16.0f)) {
            chosenPos = Vector2f(spawnX, spawnY);
            foundCleanSpot = true;
            break;
        }
    }

    if (!foundCleanSpot) {
        PhysicsRectangle* fallbackPlat = allowedPlatforms[rand() % static_cast<int>(allowedPlatforms.size())];
        float platTop = fallbackPlat->getCenter().y - (fallbackPlat->getSize().y / 2.0f);
        chosenPos = Vector2f(fallbackPlat->getCenter().x - (w / 2.0f), platTop - h - 24.0f);
    }

    for (HammerItem& item : hammers) {
        if (!item.active) {
            item.shape.setSize(Vector2f(w, h));
            item.shape.setFillColor(Color::Yellow);
            item.shape.setPosition(chosenPos);
            item.active = true;
            return;
        }
    }

    HammerItem newItem;
    newItem.shape.setSize(Vector2f(w, h));
    newItem.shape.setFillColor(Color::Yellow);
    newItem.shape.setPosition(chosenPos);
    newItem.active = true;
    hammers.push_back(newItem);
}

void ClearHammers(vector<HammerItem>& hammers) {
    for (HammerItem& item : hammers) {
        item.active = false;
        item.shape.setPosition(Vector2f(-3000.0f, -3000.0f));
    }
}

void ClearBarrels(vector<Barrel>& barrels) {
    for (Barrel& b : barrels) {
        if (b.body != nullptr) {
            b.body->setCenter(Vector2f(-3000.0f, -3000.0f));
            b.body->setVelocity(Vector2f(0.0f, 0.0f));
        }
        b.active = false;
    }
}

int main() {
    srand(static_cast<unsigned int>(time(nullptr)));

    RenderWindow window(VideoMode(800, 600), "Donkey Kong - Level 1");
    window.setView(View(FloatRect(0.f, 0.f, 800.f, 600.f)));
    window.setKeyRepeatEnabled(false);

    World world(Vector2f(0, GRAVITY));

    vector<PhysicsRectangle*> platforms;
    vector<RectangleShape> ladders;
    vector<Barrel> barrels;
    vector<HammerItem> hammers;

    // 1. Centered 6-tier Donkey Kong layout inside 800x600
    AddPlatform(world, platforms, Vector2f(680, 20), Vector2f(400, 570)); // 0: Floor 1
    AddPlatform(world, platforms, Vector2f(600, 20), Vector2f(360, 470)); // 1: Floor 2
    AddPlatform(world, platforms, Vector2f(600, 20), Vector2f(440, 370)); // 2: Floor 3
    AddPlatform(world, platforms, Vector2f(600, 20), Vector2f(360, 270)); // 3: Floor 4
    AddPlatform(world, platforms, Vector2f(600, 20), Vector2f(440, 170)); // 4: Floor 5
    AddPlatform(world, platforms, Vector2f(220, 20), Vector2f(400, 80));  // 5: Floor 6 (Boss)

    // 2. Ladders connecting each floor cleanly
    AddLadder(ladders, Vector2f(580, 458), 104.0f); // Floor 1 -> 2
    AddLadder(ladders, Vector2f(200, 358), 104.0f); // Floor 2 -> 3
    AddLadder(ladders, Vector2f(580, 258), 104.0f); // Floor 3 -> 4
    AddLadder(ladders, Vector2f(200, 158), 104.0f); // Floor 4 -> 5
    AddLadder(ladders, Vector2f(450, 68), 94.0f);   // Floor 5 -> 6

    // 3. Screen boundaries
    PhysicsRectangle leftWall, rightWall;
    leftWall.setSize(Vector2f(10, 600));
    leftWall.setOrigin(5.f, 300.f);
    leftWall.setCenter(Vector2f(55, 300));
    leftWall.setStatic(true);
    world.AddPhysicsBody(leftWall);

    rightWall.setSize(Vector2f(10, 600));
    rightWall.setOrigin(5.f, 300.f);
    rightWall.setCenter(Vector2f(745, 300));
    rightWall.setStatic(true);
    world.AddPhysicsBody(rightWall);

    // 4. Player (Jumpman) standing directly on Floor 1 top (top y = 560, height = 32 -> center y = 544)
    PhysicsRectangle player;
    player.setSize(Vector2f(24, 32));
    player.setOrigin(12.f, 16.f);
    player.setCenter(Vector2f(100.0f, 544.0f));
    player.setFillColor(Color::Blue);
    world.AddPhysicsBody(player);

    // 5. Hammers & Boss aligned on platforms
    bool hasHammer = false;
    long hammerSpawnTimer = 0;
    long hammerCooldownMS = 0;
    int score = 0;
    int finalScore = 0;

    SpawnHammerRandomly(hammers, platforms, ladders, MAX_HAMMERS_NORMAL);

    // Floor 6 top is y = 70 -> boss height 40 -> y = 30
    RectangleShape bossShape(Vector2f(36, 40));
    bossShape.setFillColor(Color(180, 50, 120));
    bossShape.setPosition(360.0f, 30.0f);
    bool bossAlive = true;

    Font uiFont;
    bool fontLoaded = uiFont.loadFromFile("arial.ttf");
    if (!fontLoaded) {
        fontLoaded = uiFont.loadFromFile("C:/Windows/Fonts/arial.ttf");
    }

    Text hudText;
    if (fontLoaded) {
        hudText.setFont(uiFont);
        hudText.setCharacterSize(18);
        hudText.setFillColor(Color::White);
        hudText.setPosition(20.0f, 15.0f);
    }

    Text statusText;
    if (fontLoaded) {
        statusText.setFont(uiFont);
        statusText.setCharacterSize(30);
        statusText.setFillColor(Color::Yellow);
        statusText.setPosition(160.0f, 230.0f);
    }

    RectangleShape titleOverlay(Vector2f(700.0f, 460.0f));
    titleOverlay.setPosition(50.0f, 70.0f);
    titleOverlay.setFillColor(Color(15, 15, 25, 235));
    titleOverlay.setOutlineThickness(2.0f);
    titleOverlay.setOutlineColor(Color(100, 200, 255));

    Text titleText;
    if (fontLoaded) {
        titleText.setFont(uiFont);
        titleText.setCharacterSize(36);
        titleText.setFillColor(Color(255, 210, 60));
        titleText.setPosition(215.0f, 95.0f);
        titleText.setString("DONKEY KONG - LEVEL 1");
    }

    Text guideText;
    if (fontLoaded) {
        guideText.setFont(uiFont);
        guideText.setCharacterSize(20);
        guideText.setFillColor(Color::White);
        guideText.setPosition(85.0f, 160.0f);
        guideText.setString(
            "CONTROLS:\n"
            "  Left / Right : Move   |   Up / Down : Climb Ladders   |   Space : Jump\n\n"
            "HAMMER ITEM:\n"
            "  Pick up yellow hammers to smash barrels and defeat the boss.\n\n"
            "SCORING:\n"
            "  +" + to_string(HAMMER_BARREL_SCORE) + " pts per barrel smashed with a hammer\n"
            "  +" + to_string(TIME_BONUS_PER_SEC) + " pts per remaining second when you clear faster\n\n"
            "RESET:\n"
            "  Press [R] anytime to return to the title screen and reset"
        );
    }

    Text startPromptText;
    if (fontLoaded) {
        startPromptText.setFont(uiFont);
        startPromptText.setCharacterSize(26);
        startPromptText.setFillColor(Color(120, 255, 140));
        startPromptText.setPosition(235.0f, 470.0f);
        startPromptText.setString("Press SPACE to Start!");
    }

    bool isGrounded = true;
    bool isClimbing = false;
    bool isJumping = false;
    bool spaceMustBeReleased = false;
    bool restartPressedLastFrame = false;
    float jumpStartY = 544.0f;
    float climbStartBottomY = 560.0f;
    long jumpGraceMS = 0;
    long climbExitCooldownMS = 0;

    player.onCollision = [&](PhysicsBodyCollisionResult result) {
        if (isClimbing || isJumping) return;

        for (PhysicsRectangle* plat : platforms) {
            if (result.object2 == *plat) {
                float halfH = player.getSize().y / 2.0f;
                float playerTop = player.getCenter().y - halfH;
                float playerBottom = player.getCenter().y + halfH;
                float platTop = plat->getCenter().y - (plat->getSize().y / 2.0f);
                float platBottom = plat->getCenter().y + (plat->getSize().y / 2.0f);

                if (player.getVelocity().y < 0.0f && playerTop >= platBottom - 14.0f) {
                    isGrounded = false;
                    player.setVelocity(Vector2f(player.getVelocity().x, 0.15f));
                    continue;
                }

                if (jumpGraceMS <= 0 && playerBottom <= platTop + 8.0f && player.getVelocity().y >= 0.0f) {
                    isGrounded = true;
                    isClimbing = false;
                    player.setVelocity(Vector2f(player.getVelocity().x, 0.0f));
                }
            }
        }
        };

    GameState gameState = GameState::Title;
    float remainingTime = TIME_LIMIT_SECONDS;
    long barrelSpawnTimer = 0;

    Clock clock;
    Time lastTime = clock.getElapsedTime();

    auto ResetGame = [&](GameState nextState) {
        player.setCenter(Vector2f(100.0f, 544.0f));
        player.setVelocity(Vector2f(0.0f, 0.0f));
        player.setFillColor(Color::Blue);

        ClearBarrels(barrels);
        ClearHammers(hammers);
        barrelSpawnTimer = 0;

        remainingTime = TIME_LIMIT_SECONDS;
        hasHammer = false;
        hammerSpawnTimer = 0;
        hammerCooldownMS = 0;
        score = 0;
        finalScore = 0;
        bossAlive = true;
        SpawnHammerRandomly(hammers, platforms, ladders, MAX_HAMMERS_NORMAL);

        isGrounded = true;
        isClimbing = false;
        isJumping = false;
        spaceMustBeReleased = true;
        jumpStartY = 544.0f;
        climbStartBottomY = 560.0f;
        jumpGraceMS = 150;
        climbExitCooldownMS = 0;
        gameState = nextState;
        lastTime = clock.getElapsedTime();
        };

    while (window.isOpen()) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
            }
        }

        Time currentTime = clock.getElapsedTime();
        long deltaMS = (currentTime - lastTime).asMilliseconds();

        if (deltaMS > 9) {
            lastTime = currentTime;
            float deltaSec = deltaMS / 1000.0f;

            if (jumpGraceMS > 0) {
                jumpGraceMS -= deltaMS;
                if (jumpGraceMS < 0) jumpGraceMS = 0;
            }

            if (climbExitCooldownMS > 0) {
                climbExitCooldownMS -= deltaMS;
                if (climbExitCooldownMS < 0) climbExitCooldownMS = 0;
            }

            if (hammerCooldownMS > 0) {
                hammerCooldownMS -= deltaMS;
                if (hammerCooldownMS < 0) hammerCooldownMS = 0;
            }

            bool spaceHeld = Keyboard::isKeyPressed(Keyboard::Space);
            if (!spaceHeld) {
                spaceMustBeReleased = false;
            }

            bool rNow = Keyboard::isKeyPressed(Keyboard::R);
            if (rNow && !restartPressedLastFrame) {
                ResetGame(GameState::Title);
            }
            restartPressedLastFrame = rNow;

            if (gameState == GameState::Title) {
                if (spaceHeld && !spaceMustBeReleased) {
                    ResetGame(GameState::Playing);
                }
            }
            else if (gameState == GameState::Playing) {
                remainingTime -= deltaSec;
                if (remainingTime <= 0.0f) {
                    remainingTime = 0.0f;
                    gameState = GameState::TimeOut;
                }

                if (hasHammer) {
                    player.setFillColor(Color::Yellow);
                }
                else {
                    player.setFillColor(Color::Blue);
                }

                int currentMaxHammers = hasHammer ? MAX_HAMMERS_WITH_HAMMER : MAX_HAMMERS_NORMAL;
                if (CountActiveHammers(hammers) < currentMaxHammers) {
                    hammerSpawnTimer += deltaMS;
                    if (hammerSpawnTimer >= HAMMER_SPAWN_INTERVAL) {
                        hammerSpawnTimer = 0;
                        SpawnHammerRandomly(hammers, platforms, ladders, currentMaxHammers);
                    }
                }
                else {
                    hammerSpawnTimer = 0;
                }

                barrelSpawnTimer += deltaMS;
                if (barrelSpawnTimer >= BARREL_SPAWN_INTERVAL) {
                    barrelSpawnTimer = 0;

                    PhysicsCircle* barrelBody = new PhysicsCircle();
                    barrelBody->setRadius(12.0f);
                    barrelBody->setOrigin(12.0f, 12.0f);
                    barrelBody->setCenter(Vector2f(620.0f, 145.0f));
                    barrelBody->setFillColor(Color(220, 120, 30));
                    barrelBody->setStatic(true);
                    world.AddPhysicsBody(*barrelBody);

                    Barrel newBarrel;
                    newBarrel.body = barrelBody;
                    newBarrel.dirX = -1;
                    newBarrel.velX = -BARREL_SPEED;
                    newBarrel.velY = 0.0f;
                    newBarrel.dropping = false;
                    newBarrel.wallBouncing = false;
                    newBarrel.lastLandedFloorIndex = 4; // Floor 5 (top y = 160)
                    newBarrel.active = true;
                    barrels.push_back(newBarrel);
                }

                bool wasClimbing = isClimbing;
                bool upPressed = Keyboard::isKeyPressed(Keyboard::Up);
                bool downPressed = Keyboard::isKeyPressed(Keyboard::Down);
                bool nearLadder = CanClimbLadder(player, ladders, upPressed, downPressed);

                if (nearLadder && (upPressed || downPressed) && climbExitCooldownMS <= 0) {
                    if (!isClimbing) {
                        climbStartBottomY = player.getCenter().y + (player.getSize().y / 2.0f);
                        if (downPressed && !upPressed) {
                            player.setCenter(Vector2f(player.getCenter().x, player.getCenter().y + 8.0f));
                        }
                    }
                    isClimbing = true;
                    isGrounded = false;
                    isJumping = false;
                }
                else if (!nearLadder && !upPressed) {
                    isClimbing = false;
                }

                Vector2f vel(0.0f, 0.0f);

                if (isClimbing) {
                    if (Keyboard::isKeyPressed(Keyboard::Left)) {
                        vel.x = -PLAYER_SPEED * 0.5f;
                    }
                    else if (Keyboard::isKeyPressed(Keyboard::Right)) {
                        vel.x = PLAYER_SPEED * 0.5f;
                    }

                    if (upPressed) {
                        vel.y = -CLIMB_SPEED;
                    }
                    else if (downPressed) {
                        vel.y = CLIMB_SPEED;
                    }

                    player.setVelocity(Vector2f(0.0f, 0.0f));
                    player.setCenter(Vector2f(
                        player.getCenter().x + vel.x * deltaMS,
                        player.getCenter().y + vel.y * deltaMS
                    ));

                    float halfH = player.getSize().y / 2.0f;
                    float playerBottom = player.getCenter().y + halfH;
                    bool exitedLadder = false;

                    for (PhysicsRectangle* plat : platforms) {
                        float platTop = plat->getCenter().y - (plat->getSize().y / 2.0f);
                        float platLeft = plat->getCenter().x - (plat->getSize().x / 2.0f);
                        float platRight = plat->getCenter().x + (plat->getSize().x / 2.0f);
                        bool withinPlatX = (player.getCenter().x + 14.0f >= platLeft) && (player.getCenter().x - 14.0f <= platRight);

                        bool isUpperPlatform = platTop < (climbStartBottomY - 25.0f);
                        if (upPressed && isUpperPlatform && withinPlatX && playerBottom <= platTop + 6.0f && playerBottom >= platTop - 16.0f) {
                            player.setCenter(Vector2f(player.getCenter().x, platTop - halfH));
                            player.setVelocity(Vector2f(vel.x, 0.0f));
                            isClimbing = false;
                            isGrounded = true;
                            isJumping = false;
                            climbExitCooldownMS = 350;
                            exitedLadder = true;
                            break;
                        }

                        bool isLowerPlatform = platTop > (climbStartBottomY + 25.0f);
                        if (downPressed && isLowerPlatform && withinPlatX && playerBottom >= platTop - 2.0f && playerBottom <= platTop + 16.0f) {
                            player.setCenter(Vector2f(player.getCenter().x, platTop - halfH));
                            player.setVelocity(Vector2f(vel.x, 0.0f));
                            isClimbing = false;
                            isGrounded = true;
                            isJumping = false;
                            climbExitCooldownMS = 250;
                            exitedLadder = true;
                            break;
                        }
                    }

                    if (!exitedLadder && !CanClimbLadder(player, ladders, upPressed, downPressed)) {
                        isClimbing = false;
                        climbExitCooldownMS = 200;
                        ResolvePlatformOverlapIfNotClimbing(player, platforms);
                    }
                }
                else {
                    if (wasClimbing) {
                        ResolvePlatformOverlapIfNotClimbing(player, platforms);
                    }

                    world.UpdatePhysics(deltaMS);
                    vel = player.getVelocity();

                    if (wasClimbing && climbExitCooldownMS <= 0 && !IsStandingOnPlatform(player, platforms, isJumping) && vel.y < 0.18f) {
                        vel.y = 0.18f;
                    }

                    if (Keyboard::isKeyPressed(Keyboard::Left)) {
                        vel.x = -PLAYER_SPEED;
                    }
                    else if (Keyboard::isKeyPressed(Keyboard::Right)) {
                        vel.x = PLAYER_SPEED;
                    }
                    else {
                        vel.x = 0.0f;
                    }

                    if (isJumping && (jumpStartY - player.getCenter().y) >= MAX_JUMP_HEIGHT) {
                        isJumping = false;
                        player.setCenter(Vector2f(player.getCenter().x, jumpStartY - MAX_JUMP_HEIGHT));
                    }

                    bool standingNow = IsStandingOnPlatform(player, platforms, isJumping);
                    if (jumpGraceMS <= 0 && !isJumping && standingNow && vel.y >= 0.0f) {
                        isGrounded = true;
                    }
                    else if (!standingNow) {
                        isGrounded = false;
                    }

                    if (spaceHeld && !spaceMustBeReleased && isGrounded && !isJumping && jumpGraceMS <= 0) {
                        jumpStartY = player.getCenter().y;
                        vel.y = JUMP_VELOCITY;
                        isGrounded = false;
                        isJumping = true;
                        spaceMustBeReleased = true;
                        jumpGraceMS = 120;
                    }

                    if (!isGrounded) {
                        vel.y += GRAVITY * deltaMS;
                        if (vel.y > MAX_FALL_SPEED) {
                            vel.y = MAX_FALL_SPEED;
                        }
                    }
                    else if (!isJumping) {
                        SnapToPlatformTopIfNeeded(player, platforms);
                        vel.y = 0.0f;
                    }

                    player.setVelocity(vel);
                }

                for (HammerItem& item : hammers) {
                    if (item.active && player.getGlobalBounds().intersects(item.shape.getGlobalBounds())) {
                        item.active = false;
                        item.shape.setPosition(Vector2f(-3000.0f, -3000.0f));
                        hasHammer = true;
                        int activeCount = 0;
                        for (HammerItem& h : hammers) {
                            if (h.active) {
                                ++activeCount;
                                if (activeCount > MAX_HAMMERS_WITH_HAMMER) {
                                    h.active = false;
                                    h.shape.setPosition(Vector2f(-3000.0f, -3000.0f));
                                }
                            }
                        }
                        cout << "[HAMMER] Hammer acquired!" << endl;
                    }
                }

                if (bossAlive && player.getGlobalBounds().intersects(bossShape.getGlobalBounds())) {
                    if (hasHammer) {
                        hasHammer = false;
                        bossAlive = false;
                        player.setFillColor(Color::Blue);
                        int timeBonus = static_cast<int>(ceil(remainingTime)) * TIME_BONUS_PER_SEC;
                        finalScore = score + timeBonus;
                        gameState = GameState::Cleared;
                        cout << "[BOSS] Defeated with hammer! Final score=" << finalScore << endl;
                    }
                    else if (hammerCooldownMS <= 0) {
                        gameState = GameState::GameOver;
                    }
                }

                FloatRect playerRect(
                    player.getCenter().x - player.getSize().x / 2.0f,
                    player.getCenter().y - player.getSize().y / 2.0f,
                    player.getSize().x,
                    player.getSize().y
                );

                const float barrelRadius = 12.0f;

                for (size_t i = 0; i < barrels.size(); ++i) {
                    Barrel& b = barrels[i];
                    if (!b.active || b.body == nullptr) continue;

                    Vector2f bPos = b.body->getCenter();

                    // Despawn when reaching the left end of Floor 1 (platforms[0], top y = 560)
                    if (b.lastLandedFloorIndex == 0 && !b.dropping && bPos.x <= SCREEN_BOUNCE_LEFT_X + 3.0f) {
                        b.active = false;
                        b.body->setCenter(Vector2f(-3000.0f, -3000.0f));
                        b.body->setVelocity(Vector2f(0.0f, 0.0f));
                        continue;
                    }

                    // 1. Drop down to the lower platform when reaching the end of the current platform
                    if (!b.dropping && b.lastLandedFloorIndex > 0) {
                        PhysicsRectangle* currentPlat = platforms[b.lastLandedFloorIndex];
                        float platLeft = currentPlat->getCenter().x - (currentPlat->getSize().x / 2.0f);
                        float platRight = currentPlat->getCenter().x + (currentPlat->getSize().x / 2.0f);

                        if (bPos.x < platLeft - 2.0f || bPos.x > platRight + 2.0f) {
                            b.dropping = true;
                            b.wallBouncing = false;
                            b.velX = b.dirX * BARREL_SPEED;
                            b.velY = 0.08f;
                        }
                    }

                    if (b.dropping) {
                        b.velY += BARREL_FALL_GRAVITY * deltaMS;
                        if (b.velY > BARREL_MAX_FALL_SPEED) {
                            b.velY = BARREL_MAX_FALL_SPEED;
                        }
                        bPos.x += b.velX * deltaMS;
                        bPos.y += b.velY * deltaMS;

                        if (bPos.x - barrelRadius < SCREEN_BOUNCE_LEFT_X) {
                            bPos.x = SCREEN_BOUNCE_LEFT_X + barrelRadius;
                            b.dirX = 1;
                            b.velX = BARREL_WALL_BOUNCE_X_SPEED;
                        }
                        else if (bPos.x + barrelRadius > SCREEN_BOUNCE_RIGHT_X) {
                            bPos.x = SCREEN_BOUNCE_RIGHT_X - barrelRadius;
                            b.dirX = -1;
                            b.velX = -BARREL_WALL_BOUNCE_X_SPEED;
                        }

                        if (b.velY > 0.0f) {
                            int targetFloorIdx = b.wallBouncing ? b.lastLandedFloorIndex : (b.lastLandedFloorIndex - 1);
                            if (targetFloorIdx >= 0 && targetFloorIdx < static_cast<int>(platforms.size())) {
                                PhysicsRectangle* nextPlat = platforms[targetFloorIdx];
                                float nextPlatTop = nextPlat->getCenter().y - (nextPlat->getSize().y / 2.0f);
                                float nextPlatLeft = nextPlat->getCenter().x - (nextPlat->getSize().x / 2.0f);
                                float nextPlatRight = nextPlat->getCenter().x + (nextPlat->getSize().x / 2.0f);
                                float barrelBottom = bPos.y + barrelRadius;

                                if (bPos.x >= nextPlatLeft && bPos.x <= nextPlatRight && barrelBottom >= nextPlatTop) {
                                    bPos.y = nextPlatTop - barrelRadius;
                                    b.dropping = false;
                                    b.wallBouncing = false;
                                    b.velY = 0.0f;
                                    b.lastLandedFloorIndex = targetFloorIdx;
                                    b.velX = b.dirX * BARREL_SPEED;
                                }
                            }
                        }
                    }
                    else {
                        // 2. Roll along the platform
                        bPos.x += b.velX * deltaMS;

                        if (b.lastLandedFloorIndex >= 0 && b.lastLandedFloorIndex < static_cast<int>(platforms.size())) {
                            PhysicsRectangle* curPlat = platforms[b.lastLandedFloorIndex];
                            float curPlatTop = curPlat->getCenter().y - (curPlat->getSize().y / 2.0f);
                            bPos.y = curPlatTop - barrelRadius;
                        }

                        // 3. Bounce off the left/right screen edge and reverse direction along the platform
                        if (b.lastLandedFloorIndex > 0) {
                            if (bPos.x - barrelRadius <= SCREEN_BOUNCE_LEFT_X) {
                                bPos.x = SCREEN_BOUNCE_LEFT_X + barrelRadius + 2.0f;
                                b.dirX = 1;
                                b.velX = b.dirX * BARREL_WALL_BOUNCE_X_SPEED;
                                b.velY = BARREL_WALL_BOUNCE_VY;
                                b.dropping = true;
                                b.wallBouncing = true;
                            }
                            else if (bPos.x + barrelRadius >= SCREEN_BOUNCE_RIGHT_X) {
                                bPos.x = SCREEN_BOUNCE_RIGHT_X - barrelRadius - 2.0f;
                                b.dirX = -1;
                                b.velX = b.dirX * BARREL_WALL_BOUNCE_X_SPEED;
                                b.velY = BARREL_WALL_BOUNCE_VY;
                                b.dropping = true;
                                b.wallBouncing = true;
                            }
                        }
                    }

                    b.body->setCenter(bPos);
                    b.body->setVelocity(Vector2f(0.0f, 0.0f));

                    if (bPos.y > 650.0f) {
                        b.active = false;
                        b.body->setCenter(Vector2f(-3000.0f, -3000.0f));
                        b.body->setVelocity(Vector2f(0.0f, 0.0f));
                        continue;
                    }

                    bool hitPlayer = CheckCircleRectOverlap(bPos, barrelRadius, playerRect) ||
                        player.getGlobalBounds().intersects(b.body->getGlobalBounds());

                    if (hitPlayer) {
                        if (hasHammer) {
                            hasHammer = false;
                            hammerCooldownMS = 1500;
                            score += HAMMER_BARREL_SCORE;
                            player.setFillColor(Color::Blue);
                            b.active = false;
                            b.body->setCenter(Vector2f(-3000.0f, -3000.0f));
                            b.body->setVelocity(Vector2f(0.0f, 0.0f));
                            cout << "[HAMMER] Smashed barrel! +" << HAMMER_BARREL_SCORE << " (Score: " << score << ")" << endl;
                            continue;
                        }
                        else if (hammerCooldownMS > 0) {
                            continue;
                        }
                        else {
                            gameState = GameState::GameOver;
                            break;
                        }
                    }
                }
            }

            window.clear(Color::Black);

            for (PhysicsRectangle* plat : platforms) {
                window.draw(*plat);
            }

            for (const RectangleShape& ladder : ladders) {
                window.draw(ladder);
            }

            for (const HammerItem& item : hammers) {
                if (item.active) {
                    window.draw(item.shape);
                }
            }

            if (bossAlive) {
                window.draw(bossShape);
            }

            for (const Barrel& b : barrels) {
                if (b.active && b.body != nullptr) {
                    window.draw(*b.body);
                }
            }

            window.draw(player);

            if (fontLoaded) {
                if (gameState == GameState::Title) {
                    window.draw(titleOverlay);
                    window.draw(titleText);
                    window.draw(guideText);
                    window.draw(startPromptText);
                }
                else {
                    int secDisplay = static_cast<int>(ceil(remainingTime));
                    string hammerInfo = hasHammer ? " | HAMMER: READY" : " | HAMMER: NONE";
                    hudText.setString(
                        "TIME: " + to_string(secDisplay) + "s" +
                        " | SCORE: " + to_string(score) +
                        hammerInfo + " | [R] Reset"
                    );
                    window.draw(hudText);

                    if (gameState == GameState::Cleared) {
                        statusText.setString(
                            "BOSS DEFEATED! STAGE CLEAR!\nFINAL SCORE: " + to_string(finalScore) +
                            "\nPress R to Reset"
                        );
                        window.draw(statusText);
                    }
                    else if (gameState == GameState::GameOver) {
                        statusText.setString("GAME OVER!\nPress R to Reset");
                        window.draw(statusText);
                    }
                    else if (gameState == GameState::TimeOut) {
                        statusText.setString("TIME'S UP!\nPress R to Reset");
                        window.draw(statusText);
                    }
                }
            }

            window.display();
        }
    }

    for (PhysicsRectangle* plat : platforms) {
        delete plat;
    }
    for (Barrel& b : barrels) {
        delete b.body;
    }

    return 0;
}
// Run program: Ctrl + F5 or Debug > Start Without Debugging menu
// Debug program: F5 or Debug > Start Debugging menu

// Tips for Getting Started: 
//   1. Use the Solution Explorer window to add/manage files
//   2. Use the Team Explorer window to connect to source control
//   3. Use the Output window to see build output and other messages
//   4. Use the Error List window to view errors
//   5. Go to Project > Add New Item to create new code files, or Project > Add Existing Item to add existing code files to the project
//   6. In the future, to open this project again, go to File > Open > Project and select the .sln file
