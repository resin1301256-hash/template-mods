#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <vector>

using namespace geode::prelude;

struct Bullet {
    CCSprite* sprite;
    CCPoint pos;
};

struct BlackHole {
    CCSprite* sprite;
    CCPoint pos;
    float timer;
};

class $modify(GodModePlayLayer, PlayLayer) {
    struct Fields {
        bool isGiant = false;
        std::vector<Bullet> bullets;
        std::vector<BlackHole> blackHoles;
    };

    void destroyOrFlingObject(GameObject* obj, CCPoint sourcePos, bool fling) {
        if (!obj || obj->m_isDisabled) return;

        obj->m_isDisabled = true;
        obj->setHasNoEffects(true);

        if (fling) {
            CCPoint dir = ccpNormalize(ccpSub(obj->getPosition(), sourcePos));
            if (dir.x == 0 && dir.y == 0) dir = ccp(1, 1);
            
            auto move = CCMoveBy::create(0.8f, ccpMult(dir, 800.0f));
            auto rotate = CCRotateBy::create(0.8f, 720.0f);
            auto hide = CCHide::create();
            obj->runAction(CCSequence::create(CCSpawn::create(move, rotate, nullptr), hide, nullptr));
        } else {
            obj->setVisible(false);
        }
    }

    void spawnExplosion(CCPoint pos, ccColor4F color) {
        auto particles = CCParticleExplosion::create();
        particles->setPosition(pos);
        particles->setStartColor(color);
        particles->setEndColor(ccc4f(0.1f, 0.1f, 0.1f, 0.0f));
        particles->setLife(0.4f);
        particles->setTotalParticles(30);
        particles->setAutoRemoveOnFinish(true);
        m_objectLayer->addChild(particles, 100);
    }

    void fireBullet() {
        auto sprite = CCSprite::createWithSpriteFrameName("fireball_01_001.png");
        if (!sprite) sprite = CCSprite::create("square.png");
        
        CCPoint startPos = m_player1->getPosition();
        sprite->setPosition(startPos);
        sprite->setScale(1.2f);
        sprite->setColor(ccc3(255, 100, 0));
        m_objectLayer->addChild(sprite, 50);

        m_fields->bullets.push_back({sprite, startPos});
        FMODAudioEngine::sharedEngine()->playEffect("shoot01.ogg");
    }

    void toggleGiant() {
        m_fields->isGiant = !m_fields->isGiant;
        float targetScale = m_fields->isGiant ? 3.0f : 1.0f;
        
        m_player1->runAction(CCScaleTo::create(0.25f, targetScale));
        FMODAudioEngine::sharedEngine()->playEffect("explode_11.ogg");
        spawnExplosion(m_player1->getPosition(), ccc4f(1.0f, 0.8f, 0.0f, 1.0f));
    }

    void spawnBlackHole() {
        auto sprite = CCSprite::createWithSpriteFrameName("portal_01_front_001.png");
        if (!sprite) sprite = CCSprite::create("square.png");

        CCPoint holePos = ccpAdd(m_player1->getPosition(), ccp(180.0f, 20.0f));
        sprite->setPosition(holePos);
        sprite->setColor(ccc3(20, 0, 40));
        sprite->setScale(2.5f);
        sprite->runAction(CCRepeatForever::create(CCRotateBy::create(1.0f, -720.0f)));
        m_objectLayer->addChild(sprite, 60);

        m_fields->blackHoles.push_back({sprite, holePos, 2.0f});
        FMODAudioEngine::sharedEngine()->playEffect("magic_01.ogg");
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_player1 || !m_objects) return;

        CCPoint playerPos = m_player1->getPosition();

        // 1. Гигант (K / Л)
        if (m_fields->isGiant) {
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj->m_isDisabled && ccpDistance(playerPos, obj->getPosition()) < 85.0f) {
                    destroyOrFlingObject(obj, playerPos, true);
                }
            }
        }

        // 2. Пули (L / Д)
        for (int i = m_fields->bullets.size() - 1; i >= 0; --i) {
            auto& b = m_fields->bullets[i];
            b.pos.x += 1200.0f * dt;
            b.sprite->setPosition(b.pos);

            bool hit = false;
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj->m_isDisabled && ccpDistance(b.pos, obj->getPosition()) < 25.0f) {
                    hit = true;
                    break;
                }
            }

            if (hit || b.pos.x > playerPos.x + 800.0f) {
                if (hit) {
                    FMODAudioEngine::sharedEngine()->playEffect("explode_11.ogg");
                    spawnExplosion(b.pos, ccc4f(1.0f, 0.4f, 0.0f, 1.0f));
                    for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                        if (!obj->m_isDisabled && ccpDistance(b.pos, obj->getPosition()) <= 150.0f) {
                            destroyOrFlingObject(obj, b.pos, false);
                        }
                    }
                }
                b.sprite->removeFromParent();
                m_fields->bullets.erase(m_fields->bullets.begin() + i);
            }
        }

        // 3. Чёрная дыра (J / О)
        for (int i = m_fields->blackHoles.size() - 1; i >= 0; --i) {
            auto& bh = m_fields->blackHoles[i];
            bh.timer -= dt;

            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj->m_isDisabled) {
                    float dist = ccpDistance(bh.pos, obj->getPosition());
                    if (dist < 260.0f) {
                        CCPoint pull = ccpNormalize(ccpSub(bh.pos, obj->getPosition()));
                        obj->setPosition(ccpAdd(obj->getPosition(), ccpMult(pull, 500.0f * dt)));
                        obj->setScale(obj->getScale() * 0.96f);

                        if (dist < 30.0f) {
                            destroyOrFlingObject(obj, bh.pos, false);
                        }
                    }
                }
            }

            if (bh.timer <= 0.0f) {
                FMODAudioEngine::sharedEngine()->playEffect("explode_11.ogg");
                spawnExplosion(bh.pos, ccc4f(0.5f, 0.0f, 1.0f, 1.0f));
                bh.sprite->removeFromParent();
                m_fields->blackHoles.erase(m_fields->blackHoles.begin() + i);
            }
        }
    }
};

class $modify(UILayer) {
    void keyDown(enumKeyCodes key) {
        UILayer::keyDown(key);

        if (auto* pl = static_cast<GodModePlayLayer*>(PlayLayer::get())) {
            if (key == enumKeyCodes::KEY_L) pl->fireBullet();
            if (key == enumKeyCodes::KEY_K) pl->toggleGiant();
            if (key == enumKeyCodes::KEY_J) pl->spawnBlackHole();
        }
    }
};
