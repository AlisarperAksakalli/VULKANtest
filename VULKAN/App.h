#pragma once
#define _CRT_SECURE_NO_WARNINGS

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <iostream>
#include <array>
#include <functional>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <btBulletDynamicsCommon.h>
#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_vulkan.h"
#include<filesystem>

#include "GLM.h"
#include"vulkanBuffers.h"
#include "texture.h"
#include"init.h"
#include"Pathfinding.h"
#include"Perlin.h"
using namespace init;
namespace app {
    struct Cube {
        Vec3 position;
        float yaw = 0;
        float pitch = 0;
        float gravity = 0;
        float dissolve = 0;
        float invincible = 0;
        bool blockForward = false;

    };;
    struct PhysicsCube {
        Vec3 position;
        btQuaternion rotation;
        Vec3 shape;
        float mass = 1.f;
        btRigidBody* cubeBody = nullptr;
        float timeDissolve = 0.f;

    };;
    struct ExpEffect {
        Vec3 position;
        Vec3 size;
		float duration = 0.f;

        

    };;
    double octaveNoise(
        const PerlinNoise& perlin,
        double x,
        double y,
        int octaves,
        double persistence)
    {
        double total = 0.0;
        double frequency = 1.0;
        double amplitude = 1.0;
        double maxValue = 0.0;

        for (int i = 0; i < octaves; i++)
        {
            total += perlin.noise(x * frequency, y * frequency, 0.0) * amplitude;

            maxValue += amplitude;
            amplitude *= persistence;
            frequency *= 2.0;
        }

        return total / maxValue;
    };
    
    struct PhysicsCleanupContext {
        btDiscreteDynamicsWorld* world;
        btSequentialImpulseConstraintSolver* solver;
        btCollisionDispatcher* dispatcher;
        btDefaultCollisionConfiguration* config;
        btBroadphaseInterface* broadphase;

        std::vector<btRigidBody*>* cubeBodies;
        std::vector<PhysicsCube> physicsCubes;

        btRigidBody* playerBody;
        btRigidBody* groundBody;

        btRigidBody** ragdollBody;   
    };
    void PlayExplosion(
        std::vector<SDL_AudioStream*>& playingSounds,
        SDL_AudioDeviceID audioDevice,
        SDL_AudioSpec& explosionSpec,
        Uint8* explosionData,
        Uint32 explosionLen)
    {
        SDL_AudioStream* stream =
            SDL_CreateAudioStream(&explosionSpec, nullptr);

        if (!stream)
        {
            SDL_Log("CreateAudioStream failed: %s", SDL_GetError());
            return;
        }

        if (!SDL_BindAudioStream(audioDevice, stream))
        {
            SDL_Log("BindAudioStream failed: %s", SDL_GetError());
            SDL_DestroyAudioStream(stream);
            return;
        }

        if (!SDL_PutAudioStreamData(stream, explosionData, explosionLen))
        {
            SDL_Log("PutAudioStreamData failed: %s", SDL_GetError());
            SDL_DestroyAudioStream(stream);
            return;
        }

        SDL_FlushAudioStream(stream);

        playingSounds.push_back(stream);
    }
    void CleanupAudio(
        SDL_AudioDeviceID& audioDevice,
        Uint8*& explosionData)
    {

        SDL_free(explosionData);
        explosionData = nullptr;

        SDL_CloseAudioDevice(audioDevice);
        audioDevice = 0;
    }


    static void DestroyBody(btDiscreteDynamicsWorld* world, btRigidBody* body) {
        if (!body) return;
        world->removeRigidBody(body);
        delete body->getMotionState();
        delete body->getCollisionShape();
        delete body;
    }
    bool HasLineOfSight(btDiscreteDynamicsWorld* world,
        btRigidBody* selfBody,
        btRigidBody* playerBody,
        Vec3 from, Vec3 to) {
        btVector3 btFrom(from.x, from.y, from.z);
        btVector3 btTo(to.x, to.y, to.z);

        btCollisionWorld::ClosestRayResultCallback cb(btFrom, btTo);
        world->rayTest(btFrom, btTo, cb);

        if (!cb.hasHit()) return true; // nothing at all between them

        // Hit something - only clear if it's the player capsule itself
        const btCollisionObject* hit = cb.m_collisionObject;
        return (hit == playerBody || hit == selfBody);
    }
    void CleanupPhysics(PhysicsCleanupContext& ctx) {
        for (btRigidBody* body : *ctx.cubeBodies) {
            DestroyBody(ctx.world, body);
        }
        ctx.cubeBodies->clear();
        ctx.physicsCubes.clear();   

        if (*ctx.ragdollBody) {
            DestroyBody(ctx.world, *ctx.ragdollBody);
            *ctx.ragdollBody = nullptr;
        }

        DestroyBody(ctx.world, ctx.playerBody);
        DestroyBody(ctx.world, ctx.groundBody);

        //pathfind::DestroyEnemy(ctx.world, *ctx.enemy);

        delete ctx.world;
        delete ctx.solver;
        delete ctx.dispatcher;
        delete ctx.config;
        delete ctx.broadphase;
    }
    
	int run() {
        if (initSDL() != 42) return 1;
        InitData initData;
        if (!initialization(initData)) return 1;



        btBroadphaseInterface* broadphase = new btDbvtBroadphase();

        btDefaultCollisionConfiguration* config = new btDefaultCollisionConfiguration();
        btCollisionDispatcher* dispatcher = new btCollisionDispatcher(config);

        btSequentialImpulseConstraintSolver* solver = new btSequentialImpulseConstraintSolver();

        btDiscreteDynamicsWorld* world =
            new btDiscreteDynamicsWorld(dispatcher, broadphase, solver, config);

        world->setGravity(btVector3(0, -9.81f, 0));

        // ------------------------------------------------------------------
        // Main loop
        // ------------------------------------------------------------------
        float stamina = 100.f;
		float timeScale = 1.f;
		int ammo = 10;
		float animationTime = 0.f;
		float animationTime2 = 1.f;
		float animationTime3 = 0.f;
		float animationTime4 = 0.f;
        float musicDt = 17.0f;
		bool explosive = false;
		float stunTimer = 0.f;
		bool animationWait = false;
        bool runAnimationTimeOnce = false;
        float staminaRegenDelay = 2.0f; // seconds after sprinting stops before regen starts
        float currentStaminaRegenDelay = staminaRegenDelay;
        bool running = true;
        bool hasJumped = false;
		//bool exploded = false;
        //float explosionDuration = 10.f;
		//float explosionTimer = 0.f;
        bool canJump = true;
        float cooldown = 0.5f;
        float currentCooldown = cooldown;
        //float deathRespawnTimer = 0.f;
        bool canEnemyRespawn = true;
        fov = GetFov();
        float music = GetMusic();
        std::vector<SDL_AudioStream*> playingSounds;
        std::vector<Cube> cubes;
		std::vector<pathfind::Enemy> enemies;
		std::vector<buildData> buildDatas;
        std::vector<PhysicsCube> physicsCubes;
		std::vector<ExpEffect> expEffects;
        std::vector<btRigidBody*> cubeBodies;
        std::vector<CubeGpuMesh> cubeMeshes;
        std::vector<std::pair<btRigidBody*, float>> projectileTimers;

        SDL_AudioSpec wavSpec;
        Uint8* wavData;
        Uint32 wavLen;

        if (!SDL_LoadWAV(
            "assets/sounds/slingshot.wav",
            &wavSpec,
            &wavData,
            &wavLen))
        {
            SDL_Log("%s", SDL_GetError());
        }
        SDL_AudioSpec wavSpec3;
        Uint8* wavData3;
        Uint32 wavLen3;

        if (!SDL_LoadWAV(
            "assets/sounds/music.wav",
            &wavSpec3,
            &wavData3,
            &wavLen3))
        {
            SDL_Log("%s", SDL_GetError());
        }
        SDL_AudioSpec explosionSpec;
        Uint8* explosionData;
        Uint32 explosionLen;

        SDL_LoadWAV(
            "assets/sounds/explosion.wav",
            &explosionSpec,
            &explosionData,
            &explosionLen
        );


        SDL_AudioSpec wavSpec2;
        Uint8* wavData2;
        Uint32 wavLen2;

        if (!SDL_LoadWAV(
            "assets/sounds/damage.wav",
            &wavSpec2,
            &wavData2,
            &wavLen2))
        {
            SDL_Log("%s", SDL_GetError());
        }


        // ONE device
        SDL_AudioDeviceID audioDevice =
            SDL_OpenAudioDevice(
                SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                nullptr
            );

        if (audioDevice == 0)
        {
            SDL_Log("%s", SDL_GetError());
        }


        // TWO streams
        SDL_AudioStream* stream =
            SDL_CreateAudioStream(&wavSpec, nullptr);
        SDL_AudioStream* stream2 =
            SDL_CreateAudioStream(&wavSpec3, nullptr);

        


        // Bind both streams to the SAME device
        SDL_BindAudioStream(audioDevice, stream);
        SDL_BindAudioStream(audioDevice, stream2);
		SDL_SetAudioStreamGain(stream2, music);
        
        physicsCubes.push_back({ { 0,10,0 },btQuaternion(0,0,0,1),{ 1.f,1.f,1.f },1.f });
        physicsCubes.push_back({ { 0,20,0 },btQuaternion(0,0,0,1),{ 1.f,1.f,1.f },1.f });
        physicsCubes.push_back({ { 0,5,10 },btQuaternion(0,0,0,1),{ 1.f,1.f,1.f },1.f });
        physicsCubes.push_back({ { 10,5,0 },btQuaternion(0,0,0,1),{ 1.f,1.f,1.f },1.f });
        float damageCooldown = 1.0f;
        float currentDamageCooldown = 0.f;
        float gravity = 0;
        int  frameIdx = 0;
        Vec3 position = { 0,8,-3.5f };
        float health = 100.f;
		int healingPotions = 3;
		float parryTime = 0.f;
        float runsOnce = true;
		float parryCooldown = 15.f;
		float slowCooldown = 10.f;
		float slowTime = 0.f;
        float lastHealth = health;
        PerlinNoise perlin(random_int(-10000, 10000));
        float yaw = 0.f;
        float pitch = 0.f;
        for (auto it = physicsCubes.begin(); it != physicsCubes.end(); ++it) {
            btCollisionShape* cubeShape =
                new btBoxShape(btVector3(it->shape.x / 2, it->shape.y / 2, it->shape.z / 2));
            btTransform startTransform;
            startTransform.setIdentity();
            startTransform.setOrigin(btVector3(it->position.x, it->position.y, it->position.z));

            startTransform.setRotation(it->rotation);
            btDefaultMotionState* motion =
                new btDefaultMotionState(startTransform);
            btScalar mass = it->mass;
            btVector3 inertia(0, 0, 0);

            cubeShape->calculateLocalInertia(mass, inertia);
            btRigidBody::btRigidBodyConstructionInfo cubeCI(
                mass,
                motion,
                cubeShape,
                inertia
            );

            btRigidBody* cubeBody = new btRigidBody(cubeCI);
            world->addRigidBody(cubeBody);
            it->cubeBody = cubeBody;
            cubeBodies.push_back(cubeBody);
        }

        btCollisionShape* groundShape =
            new btBoxShape(btVector3(125.0f, 0.25f, 125.0f));
        btTransform groundTransform;
        groundTransform.setIdentity();
        groundTransform.setOrigin(btVector3(0.0f, -5.f, 0.0f));
        btQuaternion rotation;
        rotation.setEulerZYX(0.0f, 0.0f, 0.0f);

        groundTransform.setRotation(rotation);
        btDefaultMotionState* groundMotion =
            new btDefaultMotionState(groundTransform);
        btScalar mass56 = 0.0f;
        btRigidBody::btRigidBodyConstructionInfo groundCI(
            mass56,
            groundMotion,
            groundShape,
            btVector3(0, 0, 0)
        );

        btRigidBody* groundBody = new btRigidBody(groundCI);
        world->addRigidBody(groundBody);
		buildDatas.push_back({ { 50,35,50 },{ 0,0,0 },{ 100,100,2 }, { 0,0.5,0.5 } });
		buildDatas.push_back({ { 30, 5, -30 },{ 0,0,0 },{ 20,20,20 }, { 1,0,0 } });
        buildDatas.push_back({ { 30, 5, 0 },{ radians(80),0,0},{20,20,20}, {0,1,0}});
        /*btCollisionShape* wallShape2 =
            new btBoxShape(btVector3(1.0f, 50.0f, 50.f));
        btTransform wallTransform2;
        wallTransform2.setIdentity();
        wallTransform2.setOrigin(btVector3(100, 35, 1));
        btQuaternion rotations2;
        rotations2.setEulerZYX(0.0f, 0.0f, 0.0f);

        wallTransform2.setRotation(rotations2);
        btDefaultMotionState* wallMotion2 =
            new btDefaultMotionState(wallTransform2);
        btScalar mass52 = 0.0f;
        btRigidBody::btRigidBodyConstructionInfo wallCI2(
            mass52,
            wallMotion2,
            wallShape2,
            btVector3(0, 0, 0)
        );

        btRigidBody* wallBody2 = new btRigidBody(wallCI2);
        world->addRigidBody(wallBody2);*/
		buildDatas.push_back({ { 100,35,1 },{ 0,0,0 },{ 2,100,100 }, { 0,0.8f,0 } });
        //buildDatas.push_back({ { 150,35,1 },{ 0,45,45},{1,50,50}});
        for (auto it = buildDatas.begin(); it != buildDatas.end(); ++it) {
            cubeMeshes.push_back(createColoredCube(
                device, physDev, cmdPool, graphicsQueue,
                { it->color.x, it->color.y, it->color.z }));
            btCollisionShape* wallShape2 =
                new btBoxShape(btVector3(it->size.x * 0.5f, it->size.y * 0.5f, it->size.z * 0.5f));
            btTransform wallTransform2;
            wallTransform2.setIdentity();
            wallTransform2.setOrigin(btVector3(it->position.x, it->position.y, it->position.z));
            wallTransform2.setRotation(it->rotation);
            btDefaultMotionState* wallMotion2 =
                new btDefaultMotionState(wallTransform2);
            btScalar mass52 = 0.0f;
            btRigidBody::btRigidBodyConstructionInfo wallCI2(
                mass52,
                wallMotion2,
                wallShape2,
                btVector3(0, 0, 0)
            );

            btRigidBody* wallBody2 = new btRigidBody(wallCI2);
			it->body = wallBody2;
            world->addRigidBody(wallBody2);
        }
        pathfind::BuildNavGrid(buildDatas); 
        btCollisionShape* playerShape =
            new btCapsuleShape(0.5f, 2.5f);
        btTransform playerStart;
        playerStart.setIdentity();
        playerStart.setOrigin(btVector3(0.0f, 8.0f, -3.5f));

        btDefaultMotionState* playerMotion =
            new btDefaultMotionState(playerStart);

        btScalar playerMass = 1.0f;
        btVector3 playerInertia(0, 0, 0);
        playerShape->calculateLocalInertia(playerMass, playerInertia);

        btRigidBody::btRigidBodyConstructionInfo playerCI(
            playerMass,
            playerMotion,
            playerShape,
            playerInertia
        );

        btRigidBody* playerBody = new btRigidBody(playerCI);
        playerBody->setAngularFactor(btVector3(0, 0, 0)); // no tipping over
        playerBody->setFriction(0.0f);
        playerBody->setRestitution(0.0f);
        playerBody->setAngularFactor(0.0f);
        playerBody->setActivationState(DISABLE_DEACTIVATION);
        world->addRigidBody(playerBody);
        btRigidBody* ragdollBody = nullptr;
        pathfind::Enemy enemy5 = pathfind::SpawnEnemy(world, Vec3{ 30.f, 8.f, 20.f });
        enemy5.canThrow = true;         // enable the ability
        enemy5.throwInterval = (static_cast<float>(random_int(100, 300)) / 100.0f);   // throw every 3 seconds (already default)
        enemy5.moveSpeed = 8.0f;
		enemies.push_back(enemy5);
        pathfind::Enemy enemy6 = pathfind::SpawnEnemy(world, Vec3{ 15.f, 8.f, 15.f });
        enemy6.canThrow = true;         // enable the ability
        enemy6.throwInterval = (static_cast<float>(random_int(100, 500)) / 100.0f);   // throw every 5 seconds
        enemy6.isTnt = true;
        enemy6.moveSpeed = 8.0f;
        enemies.push_back(enemy6);
        bool isDead = false;
        float timeForJump = 0.f;
        bool shutOff = false;
        if (music <= 0) {
			shutOff = true;
        }
        // Helper to spawn ragdoll
        auto spawnRagdoll = [&]() {
            btCollisionShape* shape = new btBoxShape(btVector3(0.5f, 0.5f, 0.5f));

            btTransform t;
            t.setIdentity();
            t.setOrigin(btVector3(position.x, position.y, position.z));

            btVector3 inertia(0, 0, 0);
            btScalar mass = 5.0f;
            shape->calculateLocalInertia(mass, inertia);

            btDefaultMotionState* motion = new btDefaultMotionState(t);
            btRigidBody::btRigidBodyConstructionInfo ci(mass, motion, shape, inertia);

            ragdollBody = new btRigidBody(ci);
            ragdollBody->setActivationState(DISABLE_DEACTIVATION);
            float dirX = cosf(pitch) * sinf(yaw);
            float dirY = sinf(pitch);
            float dirZ = cosf(pitch) * cosf(yaw);
            // Forward impulse — shoot in camera direction
            ragdollBody->applyCentralImpulse(btVector3(
                dirX * 8.f,
                dirY * 8.f + 3.f,  // slight upward kick
                dirZ * 8.f
            ));

            world->addRigidBody(ragdollBody);
            };

        // Helper to destroy ragdoll
        auto destroyRagdoll = [&]() {
            if (ragdollBody) {
                world->removeRigidBody(ragdollBody);
                delete ragdollBody->getMotionState();
                delete ragdollBody->getCollisionShape();
                delete ragdollBody;
                ragdollBody = nullptr;
            }
            };
        float deathTimer = 0.f;
        float invincibilityTimer = 0.f;
        float deathDuration = 5.f; // seconds before auto-respawn
        Uint64 startTick = SDL_GetTicks();
        Uint64 lastTime = SDL_GetTicks();

        while (running) {
            SDL_Event ev;
            Uint64 currentTime = SDL_GetTicks();
            float deltaTime = ((currentTime - lastTime) / 1000.0f) * timeScale;
            float unscaledDeltaTime = (currentTime - lastTime) / 1000.0f; // convert to seconds
            lastTime = currentTime;
            btTransform trans;
            playerBody->getMotionState()->getWorldTransform(trans);
            btVector3 origin = trans.getOrigin();

            // capsule dimensions
            float capsuleHalfHeight = 1.25f;
            float capsuleRadius = 0.5f;

            // VERY tight ray (this is key)
            float rayLength = capsuleHalfHeight + capsuleRadius + 0.1f;

            btVector3 start = origin;
            btVector3 end = origin - btVector3(0, rayLength, 0);

            btCollisionWorld::ClosestRayResultCallback rayCallback(start, end);

            // ignore self
            rayCallback.m_collisionObject = playerBody;

            world->rayTest(start, end, rayCallback);

            bool isGrounded = false;
            timeForJump += deltaTime;

            if (rayCallback.hasHit() && rayCallback.m_collisionObject != playerBody)
            {
                float hitDistance = (start - rayCallback.m_hitPointWorld).length();

                if (hitDistance <= rayLength)
                {
                    isGrounded = true;
                }
            }
            while (SDL_PollEvent(&ev)) {
                ImGui_ImplSDL3_ProcessEvent(&ev);
                if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                    if (!isDead) {
                        yaw -= ev.motion.xrel * 0.002f;  // sensitivity
                    }

                    pitch -= ev.motion.yrel * 0.002f;  // inverted Y feels natural

                    // Clamp pitch so you can't flip upside down
                    pitch = std::clamp(pitch, -1.55f, 1.55f); //1.5
                }
                if (ev.type == SDL_EVENT_QUIT) running = false;
				if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_V) {
                    if (shutOff) {
                        SDL_SetAudioStreamGain(stream2, 1.0f);
                    }
                    else {
                        SDL_SetAudioStreamGain(stream2, 0.0f);
                    }
                    shutOff = !shutOff;
				}
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_Z) {
                    canEnemyRespawn = !canEnemyRespawn;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_B && parryCooldown >= 15.f && stunTimer <= 0.f) {
                    parryTime = 1.f;
                    parryCooldown = -1.f;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_Q && slowCooldown >= 10.f && stunTimer <= 0.f) {
                    slowTime = 2.0f;
                    slowCooldown = -2.0f;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_F && ammo < 10 && ammo != 0 && health > 0) {
					currentCooldown = 0.f;
                    ammo = 0;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_R) {
                    if (isDead && deathTimer >= deathDuration) {
                        isDead = false;
                        destroyRagdoll();

                        // Re-enable player capsule
                        playerBody->setActivationState(DISABLE_DEACTIVATION);
                        playerBody->setLinearVelocity(btVector3(0, 0, 0));
                        playerBody->setCollisionFlags(playerBody->getCollisionFlags() & ~btCollisionObject::CF_NO_CONTACT_RESPONSE);

                        btTransform reset;
                        reset.setIdentity();
                        reset.setOrigin(btVector3(0.f, 8.f, -3.5f));
                        playerBody->setWorldTransform(reset);
                        playerBody->getMotionState()->setWorldTransform(reset);

                        health = 100.f;
                        ammo = 10;
                        animationTime3 = 0.f;
                        animationTime4 = 1.f;
                        animationWait = true;
                        stamina = 100.f;
                        pitch = 0.f;
                        yaw = 0.f;
                        cubes.clear();
                    }
                    else {
                        if (invincibilityTimer >= 1.0f) {
                            health = 0.f;
                        }

                    }
                }
                if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_J) {
                    bool found = false;
                    for(auto it = enemies.begin(); it != enemies.end(); ++it) {
                        if (it->alive) {
                            found = true;
                            break;
                        }
					}
                    if (!found) {
                        for (btRigidBody* body : cubeBodies) {
                            world->removeRigidBody(body);
                            delete body->getMotionState();
                            delete body->getCollisionShape();
                            delete body;
                        }

                        cubeBodies.clear();
                        physicsCubes.clear();
                        projectileTimers.clear();
                    }
                    
                }


                if (ev.type == SDL_EVENT_KEY_DOWN &&
                    ev.key.key == SDLK_N && !isDead)
                {
                    float dirX = cosf(pitch) * sinf(yaw);
                    float dirY = sinf(pitch);
                    float dirZ = cosf(pitch) * cosf(yaw);
                    btQuaternion rotatione;
                    rotatione.setEulerZYX(0, yaw, -pitch); // ZYX order
                    physicsCubes.push_back({ { position.x + dirX * 1.55f,position.y + dirY * 1.55f, position.z + dirZ * 1.55f },rotatione,{ 1.f,1.f,1.f },1.f });
                    auto& it = physicsCubes.back();
                    btCollisionShape* cubeShape =
                        new btBoxShape(btVector3(it.shape.x / 2, it.shape.y / 2, it.shape.z / 2));
                    btTransform startTransform;
                    startTransform.setIdentity();
                    startTransform.setOrigin(btVector3(it.position.x, it.position.y, it.position.z));

                    startTransform.setRotation(it.rotation);
                    btDefaultMotionState* motion =
                        new btDefaultMotionState(startTransform);
                    btScalar mass = it.mass;
                    btVector3 inertia(0, 0, 0);

                    cubeShape->calculateLocalInertia(mass, inertia);
                    btRigidBody::btRigidBodyConstructionInfo cubeCI(
                        mass,
                        motion,
                        cubeShape,
                        inertia
                    );

                    btRigidBody* cubeBody = new btRigidBody(cubeCI);
                    world->addRigidBody(cubeBody);
                    it.cubeBody = cubeBody;
                    cubeBodies.push_back(cubeBody);
                }
                if (ev.type == SDL_EVENT_KEY_DOWN &&
                    ev.key.key == SDLK_ESCAPE) running = false;
                if (ev.type == SDL_EVENT_KEY_DOWN &&
                    ev.key.key == SDLK_E && healingPotions > 0 && health < 100.f && health > 0.f) {
					healingPotions--;
                    health += static_cast<float>(random_int(15, 30));
					stamina += static_cast<float>(random_int(20, 35));
					if (health > 100.f) health = 100.f;
                }
                if (ev.type == SDL_EVENT_KEY_DOWN &&
                    ev.key.key == SDLK_SPACE && stamina >= 10 && canJump && isGrounded && !isDead && timeForJump >= 1.5f)
                {
                    hasJumped = true;
                    //gravity = -0.025f;
                    timeForJump = 0.f;
                    // apply upward impulse

                    playerBody->applyCentralImpulse(btVector3(0, 6.0f, 0));
                    currentStaminaRegenDelay = 0;
                    stamina -= 10.f; // reduce stamina on jump
                }
                if (ev.type == SDL_EVENT_KEY_DOWN &&
                    ev.key.key == SDLK_X) {
                    explosive = !explosive;
                }
                if (ev.type == SDL_EVENT_WINDOW_RESIZED ||
                    ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                    VkSwapchainKHR old = swap.swapchain;
                    swap.swapchain = VK_NULL_HANDLE;
                    // destroy everything except the old swapchain handle
                    vkDeviceWaitIdle(device);
                    for (auto fb : swap.fbs)   vkDestroyFramebuffer(device, fb, nullptr);
                    for (auto iv : swap.views) vkDestroyImageView(device, iv, nullptr);
                    vkDestroyImageView(device, swap.depthView, nullptr);
                    vkDestroyImage(device, swap.depthImage, nullptr);
                    vkFreeMemory(device, swap.depthMem, nullptr);
                    vkDestroyPipeline(device, swap.pipeline, nullptr);
                    vkDestroyPipelineLayout(device, swap.pipelineLayout, nullptr);
                    vkDestroyRenderPass(device, swap.renderPass, nullptr);
                    swap = {};
                    initData.buildSwap(old);
                }
            }


            world->stepSimulation(deltaTime, 5, 1.0f / 60.0f);
            float x, y;
            SDL_MouseButtonFlags buttons = SDL_GetMouseState(&x, &y);


            float dirX = cosf(pitch) * sinf(yaw);
            float dirY = sinf(pitch);
            float dirZ = cosf(pitch) * cosf(yaw);


            // Right vector — perpendicular to forward, on the horizontal plane
            Vec3 worldUp = { 0.0f, 1.0f, 0.0f };
            float rightX = cosf(yaw);
            float rightZ = -sinf(yaw);
            Vec3 forward = { dirX, dirY, dirZ };
            Vec3 right;
            right.x = forward.y * worldUp.z - forward.z * worldUp.y;
            right.y = forward.z * worldUp.x - forward.x * worldUp.z;
            right.z = forward.x * worldUp.y - forward.y * worldUp.x;
            float lener = sqrtf(right.x * right.x + right.y * right.y + right.z * right.z);
            right.x /= lener;
            right.y /= lener;
            right.z /= lener;
            Vec3 up;
            up.x = right.y * forward.z - right.z * forward.y;
            up.y = right.z * forward.x - right.x * forward.z;
            up.z = right.x * forward.y - right.y * forward.x;
            lener = sqrtf(up.x * up.x + up.y * up.y + up.z * up.z);
            up.x /= lener;
            up.y /= lener;
            up.z /= lener;
            currentCooldown += deltaTime;

            const bool* keys = SDL_GetKeyboardState(NULL);
            bool moving = false;
            float speed = 0.05f;

            // Forward / back — move along the direction you're LOOKING
            float moveX = 0.f, moveZ = 0.f;

            if (keys[SDL_SCANCODE_W]) { moveX += dirX; moveZ += dirZ; moving = true; }
            if (keys[SDL_SCANCODE_S]) { moveX -= dirX; moveZ -= dirZ; moving = true; }
            if (keys[SDL_SCANCODE_D]) { moveX -= rightX; moveZ -= rightZ; moving = true; }
            if (keys[SDL_SCANCODE_A]) { moveX += rightX; moveZ += rightZ; moving = true; }

            // Normalize so diagonal isn't faster
            float len = sqrtf(moveX * moveX + moveZ * moveZ);
            if (len > 0.001f) {  // avoid division by zero
                moveX /= len;
                moveZ /= len;
            }
            if (!isDead) {
                if (keys[SDL_SCANCODE_LSHIFT] && stamina > 0 && moving) {
                    speed = 0.10f;
                    stamina -= deltaTime * 15.f;
                    currentStaminaRegenDelay = 0; // reset regen delay
                    if (stamina <= 0) {
                        stamina = 0;
                        speed = 0.015f;
                    }
                }
                else {
                    if (stamina > 100.0f) {
                        stamina = 100.f;
                    }
                    else if (currentStaminaRegenDelay > staminaRegenDelay && stamina < 100) {
                        stamina += deltaTime * 13.f;
                    }
                    else {
                        currentStaminaRegenDelay += deltaTime;
                    }

                }
            }

            if (stamina == 0 || parryTime > 0.f) {
                speed = 0.015f; // drastically reduce speed when stamina is depleted
            }

            btVector3 currentVel = playerBody->getLinearVelocity();

            float targetSpeed = speed * 100.0f; // tune this

            btVector3 desiredVel(
                moveX * targetSpeed,
                currentVel.y(),
                moveZ * targetSpeed
            );

            // only override horizontal motion slightly (not full replacement)
            btVector3 finalVel(
                desiredVel.x(),
                currentVel.y(),
                desiredVel.z()
            );
            if (stunTimer > 0.f) {
				stunTimer -= deltaTime;
            }
            else {
                playerBody->setLinearVelocity(finalVel);
            }
            if (parryTime > 0.f) {
                parryTime -= deltaTime;
            }
            else {
				parryTime = 0.f;
            }
            if (slowTime > 0.f) {
                timeScale = 0.5f;
				runsOnce = true;
                slowTime -= deltaTime;
            }
            else {
                if (runsOnce) {
					timeScale = 1.f;
					runsOnce = false;
                }
                slowTime = 0.f;
            }
            
            if(parryCooldown < 15.f) {
                parryCooldown += deltaTime;
			}
            else {
				parryCooldown = 15.f;
            }
            if (slowCooldown < 10.f) {
                slowCooldown += deltaTime;
            }
            else {
                slowCooldown = 10.f;
            }
            btTransform t5;


            if (playerBody->getMotionState()) {
                playerBody->getMotionState()->getWorldTransform(t5);
            }
            else {
                t5 = playerBody->getWorldTransform(); // fallback
            }

            btVector3 pos5 = t5.getOrigin();
            if (isDead && ragdollBody) {
                deathTimer += deltaTime;
                invincibilityTimer = 0.f;
                btTransform t;
                ragdollBody->getMotionState()->getWorldTransform(t);

                btVector3 pos = t.getOrigin();

                position.x = pos.x();
                position.y = pos.y() + 0.3f;
                position.z = pos.z();

                // Sync camera rotation with cube's physics rotation
                btQuaternion rot = t.getRotation();

                // Extract yaw and pitch from quaternion
                float sinPitch = 2.0f * (rot.w() * rot.x() - rot.y() * rot.z());
                float cosPitch = 1.0f - 2.0f * (rot.x() * rot.x() + rot.y() * rot.y());

                float sinYaw = 2.0f * (rot.w() * rot.y() + rot.z() * rot.x());
                float cosYaw = 1.0f - 2.0f * (rot.y() * rot.y() + rot.z() * rot.z());


                //pitch = 0;//atan2f(sinPitch, cosPitch);
                yaw = atan2f(sinYaw, cosYaw);

                // Clamp pitch so lookat doesn't flip
                //pitch = std::clamp(pitch, -1.5f, 1.5f);
            }
            else {
                deathTimer = 0.f;
                invincibilityTimer += deltaTime;
                // Normal — read from player capsule
                btTransform t;
                playerBody->getMotionState()->getWorldTransform(t);
                btVector3 pos = t.getOrigin();
                position.x = pos.x();
                position.y = pos.y() + 1.f;
                position.z = pos.z();
            }
            for (auto enemy = enemies.begin(); enemy != enemies.end(); ++enemy) {
                enemy->body->setActivationState(DISABLE_DEACTIVATION);
                if (enemy->alive) {
                    if (health > 0) {
                        pathfind::UpdateEnemyAI((*enemy), position, playerBody, deltaTime, world);
                    }
                    else {
                        pathfind::UpdateEnemyAI((*enemy), enemy->position, playerBody, deltaTime, world);
                    }
                    
                }
                if (enemy->alive && enemy->throwReady && enemy->knockbackTime <= 0.f) {

                    bool los = HasLineOfSight(world, enemy->body, playerBody, enemy->position, position);
                    if (los) {
                        if (enemy->shootWaitTime <= 0.f) {
                            enemy->throwReady = false;
                            enemy->shootWaitTime = 0.35f;
                            // Aim direction (already normalized at this point)
                            float dx = position.x - enemy->position.x;
                            float dy = position.y - enemy->position.y;
                            float dz = position.z - enemy->position.z;
                            float len = sqrtf(dx * dx + dy * dy + dz * dz);
                            if (len > 0.0001f) { dx /= len; dy /= len; dz /= len; }

                            float offset = 1.5f;
                            if (enemy->isTnt) {
                                offset = 2.5f;
                            }
                            Vec3 spawnPos = {
                                enemy->position.x + dx * offset,
                                enemy->position.y + dy * offset,
                                enemy->position.z + dz * offset
                            };

                            // Derive yaw and pitch from the throw direction - same math the enemy
                            // uses to face the player, just applied to the projectile's transform
                            float projYaw = atan2f(dx, dz);
                            float projPitch = asinf(std::clamp(dy, -1.0f, 1.0f));

                            btQuaternion projRot;
                            projRot.setEulerZYX(0.f, projYaw, -projPitch); // ZYX matches your other cube rotations

                            btQuaternion projRotPC(0, 0, 0, 1); // neutral for the physicsCubes entry - actual rotation lives on the body
                            physicsCubes.push_back({ spawnPos, projRotPC, { 1.f, 1.f, 1.f }, 1.f });
                            auto& pc = physicsCubes.back();

                            btCollisionShape* shape = new btBoxShape(btVector3(0.5f, 0.5f, 0.5f));
                            btTransform pt;
                            pt.setIdentity();
                            pt.setOrigin(btVector3(spawnPos.x, spawnPos.y, spawnPos.z));
                            pt.setRotation(projRot); // <-- this is the only line that actually changes
                            btVector3 inertia(0, 0, 0);
                            shape->calculateLocalInertia(1.0f, inertia);
                            btDefaultMotionState* motion = new btDefaultMotionState(pt);
                            btRigidBody::btRigidBodyConstructionInfo ci(1.0f, motion, shape, inertia);
                            btRigidBody* proj = new btRigidBody(ci);
                            if (enemy->isTnt) {
                                enemy->throwInterval = static_cast<float>(random_int(100, 500) / 100.0f);
                            }
                            else {
                                enemy->throwInterval = static_cast<float>(random_int(100, 300) / 100.0f);
                            }
                            
                            enemy->throwSpeed = static_cast<float>(distance3D(static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z), static_cast<double>(enemy->position.x), static_cast<double>(enemy->position.y), static_cast<double>(enemy->position.z)) * 3.2f);     // launch speed (already default)
                            proj->setLinearVelocity(btVector3(dx * enemy->throwSpeed, dy * enemy->throwSpeed + 3.0f, dz * enemy->throwSpeed));
                            proj->setActivationState(DISABLE_DEACTIVATION);
                            proj->setCcdMotionThreshold(1e-7f);   // Enable CCD
                            proj->setCcdSweptSphereRadius(0.2f);  // Approximate radius of the object
                            if (!enemy->isTnt) {
                                proj->setUserPointer((void*)(uintptr_t)4);
                            }
                            else {
                                proj->setUserPointer((void*)(uintptr_t)6);
                            }

                            world->addRigidBody(proj);
                            pc.cubeBody = proj;
                            cubeBodies.push_back(proj);
                            projectileTimers.push_back({ proj, 0.f });
                        }
                        else {
							enemy->shootWaitTime -= deltaTime;
                        }
                        
                    }
                    else {
						enemy->shootWaitTime = 0.35f;
                    }


                }
                if (enemy->alive && enemy->knockbackTime <= 0.f) {
                    btVector3 posA = playerBody->getWorldTransform().getOrigin();
                    btVector3 posB = enemy->body->getWorldTransform().getOrigin();
                    btScalar dist2 = (posA - posB).length2();
                    if (dist2 < 5.0f * 5.0f && currentDamageCooldown >= damageCooldown) {
                        currentDamageCooldown = 0.f;
                        if (parryTime <= 0.f && invincibilityTimer >= 1.f) {
                            health -= static_cast<float>(random_int(15, 30));
                        }
                        
                        if (health <= 0.f) {
                            if (healingPotions > 0 && random_int(1, 2) == 2) {
                                healingPotions -= 1;
                            }
                        }

                    }
                    if (enemy->position.y < -10.f) {
                        pathfind::DamageEnemy(world, *enemy, 1000.f);
                    }
                }
			}
            

            btDispatcher* dispatcher = world->getDispatcher();
            currentDamageCooldown += deltaTime;
            /*if (exploded && explosionTimer < explosionDuration) {
                explosionTimer += deltaTime;
            }
            else if (exploded && explosionTimer >= explosionDuration) {
                exploded = false;
                explosionTimer = 0.f;
            }*/
            
            for (size_t i = 0; i < projectileTimers.size(); ) {
                projectileTimers[i].second += deltaTime;
                if (projectileTimers[i].second >= 5.0f) {
                    btRigidBody* expired = projectileTimers[i].first;

                    // Just mark it so physicsCubes loop cleans it up naturally -
                    // teleport it below the void threshold so the fall-off check catches it
                    btTransform t;
                    expired->getMotionState()->getWorldTransform(t);
                    btVector3 pos = t.getOrigin();
                    if (pos.y() > -10.f) {
                        // Force it below the threshold so physicsCubes loop deletes it
                        pos.setY(-11.f);
                        t.setOrigin(pos);
                        expired->setWorldTransform(t);
                        expired->getMotionState()->setWorldTransform(t);
                    }
                    // Either way, remove from timer list
                    projectileTimers[i] = projectileTimers.back();
                    projectileTimers.pop_back();
                }
                else {
                    ++i;
                }
            }

            std::vector<const btCollisionObject*> wallCubesToRemove; // resolved after the loop, not during it
            int numManifolds = dispatcher->getNumManifolds();
			btCollisionObject* enemyBody = nullptr;

            for (int i = numManifolds - 1; i >= 0; --i) {
                if (i >= dispatcher->getNumManifolds())
                    continue;

                btPersistentManifold* contactManifold =
                    dispatcher->getManifoldByIndexInternal(i);

                if (!contactManifold)
                    continue;

                const btCollisionObject* obA = contactManifold->getBody0();
                const btCollisionObject* obB = contactManifold->getBody1();

                if (!obA || !obB)
                    continue;

                uintptr_t idA = (uintptr_t)obA->getUserPointer();
                uintptr_t idB = (uintptr_t)obB->getUserPointer();

                int numContacts = contactManifold->getNumContacts();

                for (int j = 0; j < numContacts; j++)
                {
                    btManifoldPoint& pt = contactManifold->getContactPoint(j);

                    if (pt.getDistance() < 1.f)
                    {
                        if (idA == 3 && idB == 2)
                        {
                            wallCubesToRemove.push_back(obA);
                            enemyBody = const_cast<btCollisionObject*>(obB);
                            break;
                        }
                        else if (idA == 2 && idB == 3)
                        {
                            wallCubesToRemove.push_back(obB);
                            enemyBody = const_cast<btCollisionObject*>(obA);
                            break;
                        }
                        if (idA == 5 || idA == 6) {
                            wallCubesToRemove.push_back(obA);
                        }
                        else if (idB == 5 || idB == 6) {
                            wallCubesToRemove.push_back(obB);
                        }
                        if ((idA == 4 && idB ==1) ||
                            (idA == 1 && idB == 4)) {
                            const btCollisionObject* proj = (idA == 4) ? obA : obB;
                            wallCubesToRemove.push_back(proj);
                            if (currentDamageCooldown >= damageCooldown) {
                                currentDamageCooldown = 0.f;
                                if (parryTime <= 0.f && invincibilityTimer >= 1.f) {
                                    health -= static_cast<float>(random_int(15, 45));
                                }
                                stunTimer += 0.5f;
                                if(health <= 0.f) {
                                    if (healingPotions > 0) {
                                        healingPotions -= 1;
                                    }
									
								}
                            }
                            break;
                        }
                    }
                }
            }

            // Now it's safe to actually remove bodies.
            for (const btCollisionObject* obj : wallCubesToRemove) {
                for (size_t k = 0; k < physicsCubes.size(); ++k) {
                    if (static_cast<const btCollisionObject*>(physicsCubes[k].cubeBody) == obj) {

                        // Read everything BEFORE any delete call
                        btRigidBody* bodyToRemove = physicsCubes[k].cubeBody;
                        uintptr_t objId = (uintptr_t)bodyToRemove->getUserPointer();
                        btVector3 vel = bodyToRemove->getLinearVelocity();
						btVector3 pos = bodyToRemove->getWorldTransform().getOrigin();
                        // Projectiles (ID 4) always get removed on contact.
                        // Wall cubes (ID 3) only count if they were moving fast enough.
                        bool shouldRemove = vel.length2() > 125.f || (objId == 5) || (objId == 6); //(objId == 4) || 
                        if (!shouldRemove) break;

                        world->removeRigidBody(bodyToRemove);
                        delete bodyToRemove->getMotionState();
                        delete bodyToRemove->getCollisionShape();
                        delete bodyToRemove;

                        if (objId == 3) {
                            for (auto enemy = enemies.begin(); enemy != enemies.end(); ++enemy) {

                                if (enemy->alive && enemyBody == enemy->body) {
                                    int criticalHitChance = random_int(1, 100);
                                    if (criticalHitChance <= 30) {
                                        std::cout << "Critical hit!" << std::endl;
                                        pathfind::DamageEnemy(world, *enemy, static_cast<float>(random_int(100, 400) / 10));
                                        enemy->knockbackTime += 0.30f;
                                    }
                                    else {
                                        pathfind::DamageEnemy(world, *enemy, static_cast<float>(random_int(50, 150) / 10));
                                        enemy->knockbackTime += 0.15f;
                                    }
                                    
                                    if (healingPotions < 3 && random_int(1, 2) == 1 && enemy->health <= 0) {
                                        healingPotions += 1;
                                    }
                                }
                            }
                            
                            
                            
                        }
                        else if (objId == 5 || objId == 6) {
							expEffects.push_back({ Vec3(pos.x(), pos.y(), pos.z()),Vec3(1.f, 1.f, 1.f), 0.f });
							PlayExplosion(playingSounds, audioDevice, explosionSpec, explosionData, explosionLen);
                            for (auto it = enemies.begin(); it != enemies.end(); ++it) {
                                if (it->alive) {
                                    btTransform t;
                                    it->body->getMotionState()->getWorldTransform(t);
                                    double dist = distance3D(t.getOrigin().x(), t.getOrigin().y(), t.getOrigin().z(), pos.x(), pos.y(), pos.z());
                                    if (dist <= 20.0) {
                                        btVector3 bodyPos = it->body->getWorldTransform().getOrigin();

                                        btVector3 direction = bodyPos - pos;
                                        btScalar distance = direction.length();

                                        if (distance > 0.001f)
                                        {
                                            direction /= distance; // normalize

                                            btScalar maxDistance = 20.0f;
                                            btScalar maxImpulse = 50.0f;

                                            // 1 at explosion, 0 at maxDistance
                                            btScalar falloff = 1.0f - btMin(distance / maxDistance, btScalar(1.0f));

                                            // Give it some upward kick
                                            direction.setY(direction.getY() + 0.2f);
                                            direction.normalize();

                                            btScalar impulse = maxImpulse * falloff;
                                            btVector3 result = btVector3(direction.x() * impulse, static_cast<btScalar>(0.5) * impulse, direction.z() * impulse);
                                            it->knockbackTime += falloff + 0.5f;
                                            pathfind::DamageEnemy(world, *it, static_cast<float>((random_int(200, 600) / 10))* falloff);
                                            it->body->applyCentralImpulse(result);
                                        }

                                        
                                        if (healingPotions < 3 && random_int(1, 2) == 1 && it->health <= 0) {
                                            healingPotions += 1;
                                        }
                                    }

                                }
                            }
                            for (auto& cube : physicsCubes)
                            {
                                // Don't apply the explosion to the cube we're about to delete
                                if (cube.cubeBody == bodyToRemove)
                                    continue;

                                btVector3 bodyPos =
                                    cube.cubeBody->getWorldTransform().getOrigin();

                                btVector3 direction = bodyPos - pos;
                                btScalar distance = direction.length();

                                if (distance > 0.001f && distance <= 20.0f)
                                {
                                    direction /= distance;

                                    btScalar falloff =
                                        1.0f - btMin(distance / 20.0f, btScalar(1.0f));

                                    direction.setY(direction.getY() + 0.2f);
                                    direction.normalize();

                                    btScalar impulse = 20.0f * falloff;
                                    btVector3 result = btVector3(direction.x() * impulse, static_cast<btScalar>(0.5) * impulse, direction.z() * impulse);

                                    cube.cubeBody->activate(true);
                                    cube.cubeBody->applyCentralImpulse(result);//direction * impulse
                                }
                            }
                            btVector3 playerBodyPos =
                                playerBody->getWorldTransform().getOrigin();

                            btVector3 direction = playerBodyPos - pos;
                            btScalar distance = direction.length();

                            if (distance > 0.001f && distance <= 20.0f && health > 0)
                            {
                                direction /= distance;

                                btScalar falloff =
                                    1.0f - btMin(distance / 20.0f, btScalar(1.0f));

                                //direction.setY(direction.getY() + 0.2f);
                                direction.normalize();

                                btScalar impulse = 20.0f * falloff;
								btVector3 result = btVector3(direction.x() * impulse, static_cast<btScalar>(0.5) * impulse, direction.z() * impulse);

                                //cube.cubeBody->activate(true);
                                playerBody->applyCentralImpulse(result);
                                stunTimer += falloff + 0.5f;
                                if (parryTime <= 0.f && invincibilityTimer >= 1.f) {
                                    health -= static_cast<float>((random_int(200, 600) / 10) * falloff);
                                }
                                if (health <= 0.f && objId == 6) {
                                    if (healingPotions > 0 && random_int(1, 2) == 2) {
                                        healingPotions -= 1;
                                    }
                                }
                                
                            }
							
                        }
                            

                        projectileTimers.erase(
                            std::remove_if(projectileTimers.begin(), projectileTimers.end(),
                                [&](const std::pair<btRigidBody*, float>& p) {
                                    return p.first == bodyToRemove;
                                }),
                            projectileTimers.end());
                        cubeBodies.erase(std::remove(cubeBodies.begin(), cubeBodies.end(), bodyToRemove), cubeBodies.end());
                        physicsCubes[k] = physicsCubes.back();
                        physicsCubes.pop_back();
                        break;
                    }
                }
            }
            for (auto it = playingSounds.begin();
                it != playingSounds.end();)
            {
                SDL_AudioStream* stream = *it;

                if (SDL_GetAudioStreamQueued(stream) == 0)
                {
                    SDL_DestroyAudioStream(stream);
                    it = playingSounds.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            /*position.x = pos5.x();
            position.y = pos5.y() + 1.f;
            position.z = pos5.z();*/
            /*Vec3 half = { 0.5f, 2.0f, 0.5f };
            Vec3 testBoxPos = { 50, 35, 50 };
            Vec3 testHalf = { 50.0f, 50.0f, 1.0f };
            AABB playerBox = makeAABB({ position.x, position.y - 0.5f, position.z },
                half);
            AABB testBox = makeAABB(testBoxPos, testHalf);
            if (intersects(testBox, playerBox)) {
                position.x -= moveX * speed;
                position.z -= moveZ * speed;
            }*/




            float t = (SDL_GetTicks() - startTick) / 1000.f;

            btTransform t00;


            // 2. Assign them to your Bullet bodies

            playerBody->getMotionState()->getWorldTransform(t00);
            playerBody->setUserPointer((void*)(uintptr_t)1);
            btVector3 positions = t00.getOrigin();
            if (positions.y() < -10.f && invincibilityTimer >= 1.f) {
                health = 0.f;
            }
            if (lastHealth != health) {
                if (lastHealth > health) {
					PlayExplosion(playingSounds, audioDevice, wavSpec2, wavData2, wavLen2);
                }
                lastHealth = health;


            }
			if (musicDt >= 17.0f) {
				musicDt = 0.f;
                SDL_PutAudioStreamData(stream2,
                    wavData3,
                    wavLen3);
                SDL_FlushAudioStream(stream2);
			}
            else {
				musicDt += unscaledDeltaTime;
            }
            if (buttons & SDL_BUTTON_MASK(SDL_BUTTON_LEFT) && currentCooldown >= cooldown && !isDead && ammo > 0 && animationTime >= 1.0f && stunTimer <= 0.f) {
                animationWait = false;
                float dirX = cosf(pitch) * sinf(yaw);
                float dirY = sinf(pitch);
                float dirZ = cosf(pitch) * cosf(yaw);
                btQuaternion rotatione;
                rotatione.setEulerZYX(0, yaw, -pitch); // ZYX order
                physicsCubes.push_back({ { position.x + dirX * 1.55f,position.y + dirY * 1.55f, position.z + dirZ * 1.55f },rotatione,{ 1.f,1.f,1.f },1.f });
                auto& it = physicsCubes.back();
                btCollisionShape* cubeShape =
                    new btBoxShape(btVector3(it.shape.x / 2, it.shape.y / 2, it.shape.z / 2));
                btTransform startTransform;
                startTransform.setIdentity();
                startTransform.setOrigin(btVector3(it.position.x, it.position.y, it.position.z));

                startTransform.setRotation(it.rotation);
                btDefaultMotionState* motion =
                    new btDefaultMotionState(startTransform);
                btScalar mass = it.mass;
                btVector3 inertia(0, 0, 0);

                cubeShape->calculateLocalInertia(mass, inertia);
                btRigidBody::btRigidBodyConstructionInfo cubeCI(
                    mass,
                    motion,
                    cubeShape,
                    inertia
                );

                btRigidBody* cubeBody = new btRigidBody(cubeCI);
                cubeBody->setLinearVelocity(btVector3(dirX * 50.f, dirY * 50.f, dirZ * 50.f)); // shoot forward
                if (!explosive) {
                    cubeBody->setUserPointer((void*)(uintptr_t)3); // mark as "wall" cube for collision logic
                }
                else {
                    cubeBody->setUserPointer((void*)(uintptr_t)5); // mark as "wall" cube for collision logic
                }
                
                world->addRigidBody(cubeBody);
                it.cubeBody = cubeBody;
                cubeBodies.push_back(cubeBody);
                currentCooldown = 0.f;
				ammo -= 1;
                SDL_PutAudioStreamData(stream,
                    wavData,
                    wavLen);
                SDL_FlushAudioStream(stream);
            }
            
            if (ammo <= 0) {
                if(runAnimationTimeOnce == false) {
                    animationTime = 0.f;
                    runAnimationTimeOnce = true;
				}
				
                if (currentCooldown >= 3.f) {
                    animationTime3 = 0.f;
                    animationTime4 = 1.f;
                    animationWait = true;
                    ammo = 10;
                    currentCooldown = 0.f;
                    animationTime = 0.f;
                }
            }
            else {
				runAnimationTimeOnce = false;
            }

            // Build MVP
            ;
            Mat4 proj = mat4_perspective(radians(fov),
                (float)swap.extent.width / swap.extent.height,
                0.01f, 1000.f);
            /*if (reverse == false) {
                nearFloat += 0.02f;
            }
            else {
                nearFloat -= 0.02f;
            }
            if (nearFloat > -2.5f) {
                reverse = true;
            }
            else if (nearFloat < -5.5f) {
                reverse = false;
            }*/
            // or -cosf depending on convention

            Mat4 view = mat4_lookat(
                position.x, position.y, position.z,                    // eye position
                position.x + dirX, position.y + dirY, position.z + dirZ,    // look target (eye + direction)
                0.f, 1.f, 0.f                        // world up vector
            );
            Mat4 modelY = mat4_rotate_y(t * 0.0f);
            Mat4 modelX = mat4_rotate_x(t * 0.0f);
            Mat4 mvp = mat4_mul(proj, mat4_mul(view, mat4_mul(modelY, modelX)));

            Frame& f = frames[frameIdx];
            vkWaitForFences(device, 1, &f.inFlight, VK_TRUE, UINT64_MAX);

            uint32_t imgIdx;
            VkResult acq = vkAcquireNextImageKHR(device, swap.swapchain, UINT64_MAX,
                f.imageAvail, VK_NULL_HANDLE, &imgIdx);
            if (acq == VK_ERROR_OUT_OF_DATE_KHR || acq == VK_SUBOPTIMAL_KHR) continue;
            VK_CHECK(acq);

            vkResetFences(device, 1, &f.inFlight);
            vkResetCommandBuffer(f.cb, 0);

            // Record
            VkCommandBufferBeginInfo cbi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
            cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vkBeginCommandBuffer(f.cb, &cbi);

            VkClearValue clears[2];
            clears[0].color = { {0.45f, 0.65f, 0.9f} }; // sky blue
            clears[1].depthStencil = { 1.f, 0 };

            VkRenderPassBeginInfo rpbi{ VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
            rpbi.renderPass = swap.renderPass;
            rpbi.framebuffer = swap.fbs[imgIdx];
            rpbi.renderArea = { {0,0}, swap.extent };
            rpbi.clearValueCount = 2;
            rpbi.pClearValues = clears;

            vkCmdBeginRenderPass(f.cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, initData.texPipe.pipeline);
            vkCmdBindDescriptorSets(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                initData.texPipe.layout, 0, 1, &initData.woodDesc.set, 0, nullptr);

            VkDeviceSize off2 = 0;
            vkCmdBindVertexBuffers(f.cb, 0, 1, &texVBuf, &off2);
            vkCmdBindIndexBuffer(f.cb, texIBuf, 0, VK_INDEX_TYPE_UINT16);


            Mat4 vp = mat4_mul(proj, view);

            for (size_t i = 0; i < physicsCubes.size(); )
            {
                auto& pc = physicsCubes[i];
                

                btTransform trans;
                pc.cubeBody->getMotionState()->getWorldTransform(trans);

                btVector3 pos = trans.getOrigin();
                btQuaternion rot = trans.getRotation();
                pc.timeDissolve += deltaTime;
                if (pos.y() < -10.f) {
                    btRigidBody* fallen = pc.cubeBody;
                    world->removeRigidBody(fallen);
                    delete fallen->getMotionState();
                    delete fallen->getCollisionShape();
                    delete fallen;

                    projectileTimers.erase(
                        std::remove_if(projectileTimers.begin(), projectileTimers.end(),
                            [&](const std::pair<btRigidBody*, float>& p) {
                                return p.first == fallen;
                            }),
                        projectileTimers.end());
                    cubeBodies.erase(std::remove(cubeBodies.begin(), cubeBodies.end(), fallen), cubeBodies.end());

                    physicsCubes[i] = physicsCubes.back();
                    physicsCubes.pop_back();
                    continue;
                }
                if (pc.cubeBody->getUserPointer() == (void*)(uintptr_t)3) {
                    if (pc.timeDissolve >= 5.f) { // wall cubes dissolve after 5 seconds
                        cubeBodies.erase(std::remove(cubeBodies.begin(), cubeBodies.end(), pc.cubeBody), cubeBodies.end());
                        world->removeRigidBody(pc.cubeBody);
                        delete pc.cubeBody->getMotionState();
                        delete pc.cubeBody->getCollisionShape();
                        delete pc.cubeBody;
                        physicsCubes[i] = physicsCubes.back();
                        physicsCubes.pop_back();

                        continue;
                    }
                }
                if (pc.cubeBody->getUserPointer() != (void*)(uintptr_t)5 && pc.cubeBody->getUserPointer() != (void*)(uintptr_t)6) {
                    Mat4 rotation = mat4_from_quaternion(rot);

                    Mat4 model =
                        mat4_mul(
                            mat4_translate(pos.x(), pos.y(), pos.z()),
                            mat4_mul(mat4_scale(pc.shape.x, pc.shape.y, pc.shape.z), rotation)
                        );

                    Mat4 mvpTex = mat4_mul(vp, model);

                    vkCmdPushConstants(
                        f.cb,
                        initData.texPipe.layout,
                        VK_SHADER_STAGE_VERTEX_BIT,
                        0,
                        sizeof(Mat4),
                        &mvpTex
                    );

                    vkCmdDrawIndexed(
                        f.cb,
                        TEX_INDEX_COUNT,
                        1,
                        0,
                        0,
                        0
                    );

                }
                ++i;
                
            }
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, initData.myObjPipe3.pipeline);
            vkCmdBindDescriptorSets(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                initData.myObjPipe3.layout, 0, 1, &initData.myObjDesc3.set, 0, nullptr);
            for (size_t i = 0; i < physicsCubes.size(); )
            {
                auto& pc = physicsCubes[i];
                btTransform trans;
                pc.cubeBody->getMotionState()->getWorldTransform(trans);

                btVector3 pos = trans.getOrigin();
                btQuaternion rot = trans.getRotation();
                if (pc.cubeBody->getUserPointer() == (void*)(uintptr_t)5 || pc.cubeBody->getUserPointer() == (void*)(uintptr_t)6) {
                    Mat4 rotation = mat4_from_quaternion(rot);

                    Mat4 model =
                        mat4_mul(
                            mat4_translate(pos.x(), pos.y(), pos.z()),
                            mat4_mul(mat4_scale(pc.shape.x, pc.shape.y, pc.shape.z), rotation)
                        );

                    Mat4 mvpTex = mat4_mul(vp, model);

                    vkCmdPushConstants(
                        f.cb,
                        initData.myObjPipe3.layout,
                        VK_SHADER_STAGE_VERTEX_BIT,
                        0,
                        sizeof(Mat4),
                        &mvpTex
                    );

                    vkCmdDrawIndexed(
                        f.cb,
                        TEX_INDEX_COUNT,
                        1,
                        0,
                        0,
                        0
                    );

                    
                }
                ++i;
            }
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, initData.burgerPipe.pipeline);
            vkCmdBindDescriptorSets(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                initData.burgerPipe.layout, 0, 1, &initData.burgerDesc.set, 0, nullptr);

            vkCmdBindVertexBuffers(f.cb, 0, 1, &texVBuf2, &off2);
            vkCmdBindIndexBuffer(f.cb, texIBuf2, 0, VK_INDEX_TYPE_UINT16);
            if (!isDead) {
                float horizontalOffset5 = -65.5f * 0.01f; //&& ammo > 0
                float verticalOffset5 = -55.5f * 0.01f;
                Mat4 modelMat2 = mat4_translate(position.x + dirX * 0.6f - right.x * horizontalOffset5 + up.x * verticalOffset5, position.y + dirY * 0.6f - right.y * horizontalOffset5 + up.y * verticalOffset5, position.z + dirZ * 0.6f - right.z * horizontalOffset5 + up.z * verticalOffset5); // place it in world
                if(currentCooldown < cooldown  && !animationWait && animationTime3 < 1.0f && animationTime4 >= 1.f) {
					animationTime3 += deltaTime * 6.f;
                    modelMat2 = mat4_translate(position.x + dirX * (0.6f - (0.3f * animationTime3)) - right.x * horizontalOffset5 + up.x * verticalOffset5, position.y + dirY * (0.6f - (0.3f * animationTime3)) - right.y * horizontalOffset5 + up.y * verticalOffset5, position.z + dirZ * (0.6f - (0.3f * animationTime3)) - right.z * horizontalOffset5 + up.z * verticalOffset5); // place it in world
				}
                if (currentCooldown < cooldown&& !animationWait && animationTime3 >= 1.0f && animationTime4 > 0.f) {
                    animationTime4 -= deltaTime * 6.f;
					modelMat2 = mat4_translate(position.x + dirX * (0.6f - (0.3f * animationTime4)) - right.x * horizontalOffset5 + up.x * verticalOffset5, position.y + dirY * (0.6f - (0.3f * animationTime4)) - right.y * horizontalOffset5 + up.y * verticalOffset5, position.z + dirZ * (0.6f - (0.3f * animationTime4)) - right.z * horizontalOffset5 + up.z * verticalOffset5); // place it in world
                }
                if(currentCooldown >= cooldown - 0.1f && ammo > 0 && !animationWait) {
                    animationTime3 = 0.f;
                    animationTime4 = 1.f;
					animationWait = true;
                    
				}
                
                Mat4 weaponRotation;

                // Normal orientation
                /*if (ammo > 0) {
                    weaponRotation = mat4_mul(
                        mat4_rotate_y(yaw + radians(90 * animationTime) ),
                        mat4_rotate_z(pitch)
                    );
                }
                else {
                    weaponRotation = mat4_mul(
                        mat4_rotate_y(yaw + radians(90)),
                        mat4_rotate_z(pitch)
                    );
                }*/
                weaponRotation = mat4_mul(
                    mat4_rotate_y(yaw + radians(90)),
                    mat4_rotate_z(pitch)
                );
                
				
                if(animationTime >= 1.0f) {
                    animationTime = 1.f;
				}
                else {
                    animationTime += deltaTime;
                }
                // Reload pose
                if (ammo <= 0)
                {
                    weaponRotation = mat4_mul(
                        weaponRotation,
                        mat4_mul(
                            mat4_rotate_x(radians(-35.0f * animationTime) ), // tilt downward
                            mat4_rotate_z(radians(40.0f * animationTime) )   // rotate sideways
                        )
                    );
                    animationTime2 = 1.f;
                }
                else {
                    if (animationTime2 <= 0.f) {
                        animationTime2 = 0.f;
                    }
                    else {
                        animationTime2 -= deltaTime;
                    }
                    weaponRotation = mat4_mul(
                        weaponRotation,
                        mat4_mul(
                            mat4_rotate_x(radians(-35.0f * animationTime2)), // tilt downward
                            mat4_rotate_z(radians(40.0f * animationTime2))   // rotate sideways
                        )
                    );
                }

                Mat4 model =
                    mat4_mul(
                        weaponRotation,
                        mat4_scale(0.05f, 0.05f, 0.05f)
                    );

                Mat4 mvp01 =
                    mat4_mul(
                        proj,
                        mat4_mul(
                            mat4_mul(view, modelMat2),
                            model
                        )
                    );
               
                vkCmdPushConstants(f.cb, initData.burgerPipe.layout,
                    VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp01);
                vkCmdDrawIndexed(f.cb, burgerIndexCount, 1, 0, 0, 0);
            }
            for (auto it = enemies.begin(); it != enemies.end(); ++it) {
                btTransform t01;
				it->body->getMotionState()->getWorldTransform(t01);
                btVector3 positions = t01.getOrigin();
                if (it->alive) {
                    float cosPitch = cos(it->pitch);
                    float sinPitch = sin(it->pitch);
                    float cosYaw = cos(it->yaw);
                    float sinYaw = sin(it->yaw);

                    btVector3 direction(
                        sinYaw * cosPitch,
                        sinPitch,
                        cosYaw * cosPitch
                    );

                    direction.normalize();
                    float leftX = -direction.z();
                    float leftZ = direction.x();

                    Mat4 modelMat2 = mat4_translate(
                        positions.x() + direction.x() * 0.6f + leftX * 0.8f,
                        positions.y() + 0.6f,
                        positions.z() + direction.z() * 0.6f + leftZ * 0.8f
                    ); // place it in world
                    Mat4 weaponRotation = mat4_mul(
                        mat4_rotate_y(it->yaw + radians(90)),
                        mat4_rotate_z(0)
                    );
                    Mat4 model =
                        mat4_mul(
                            weaponRotation,
                            mat4_scale(0.05f, 0.05f, 0.05f)
                        );

                    Mat4 mvp01 =
                        mat4_mul(
                            proj,
                            mat4_mul(
                                mat4_mul(view, modelMat2),
                                model
                            )
                        );
                    vkCmdPushConstants(f.cb, initData.burgerPipe.layout,
                        VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp01);
                    vkCmdDrawIndexed(f.cb, burgerIndexCount, 1, 0, 0, 0);
				}
            }
            //Mat4 burgerModel = mat4_mul(mat4_translate(0.f, -3.f, 10.f), mat4_scale(1.f, 1.f, 1.f));  // place it wherever you like
            //Mat4 burgerMvp = mat4_mul(proj, mat4_mul(view, burgerModel));
            //vkCmdPushConstants(f.cb, burgerPipe.layout,
            //    VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &burgerMvp);
            //vkCmdDrawIndexed(f.cb, burgerIndexCount, 1, 0, 0, 0);
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, initData.myObjPipe.pipeline);
            vkCmdBindDescriptorSets(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                initData.myObjPipe.layout, 0, 1, &initData.myObjDesc.set, 0, nullptr);
            vkCmdBindVertexBuffers(f.cb, 0, 1, &objVBuf, &off2);
            vkCmdBindIndexBuffer(f.cb, objIBuf, 0, VK_INDEX_TYPE_UINT16);

            Mat4 myObjModel = mat4_mul(mat4_mul(mat4_translate(5.f, 0.f, 20.f), mat4_mul(mat4_rotate_y(radians(90)), mat4_rotate_z(radians(-20)))), mat4_scale(10.f, 33.f, 10.f));
            Mat4 myObjMvp = mat4_mul(proj, mat4_mul(view, myObjModel)); //48.8f
            vkCmdPushConstants(f.cb, initData.myObjPipe.layout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &myObjMvp);
            vkCmdDrawIndexed(f.cb, (uint32_t)initData.myObj.mesh.indices.size(), 1, 0, 0, 0);
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, initData.myObjPipe2.pipeline);
            vkCmdBindDescriptorSets(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                initData.myObjPipe2.layout, 0, 1, &initData.myObjDesc2.set, 0, nullptr);
            vkCmdBindVertexBuffers(f.cb, 0, 1, &objVBuf2, &off2);
            vkCmdBindIndexBuffer(f.cb, objIBuf2, 0, VK_INDEX_TYPE_UINT16);

            
            //blocks
            for (int x = -32; x < 32; ++x)
            {
                for (int z = -32; z < 32; ++z)
                {
                    double n = octaveNoise(perlin,
                        x * 0.08,
                        z * 0.08,
                        5,
                        0.5);

                    int height = (int)(n * 6.0 + 8.0);

                    // Draw one vertical column
                    for (int y = 0; y <= height; ++y)
                    {
                        Mat4 model = mat4_mul(
                            mat4_translate(
                                200.f + x * 2.f,
                                -21.0f + y * 2.f,
                                200.f + z * 2.f),
                            mat4_scale(1.f, 1.f, 1.f));

                        Mat4 mvp = mat4_mul(proj, mat4_mul(view, model));

                        vkCmdPushConstants(
                            f.cb,
                            initData.myObjPipe2.layout,
                            VK_SHADER_STAGE_VERTEX_BIT,
                            0,
                            sizeof(Mat4),
                            &mvp);

                        vkCmdDrawIndexed(
                            f.cb,
                            (uint32_t)initData.myObj2.mesh.indices.size(),
                            1,
                            0,
                            0,
                            0);
                    }
                }
            }
            vkCmdBindPipeline(f.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, swap.pipeline);

            

            // --- Cube 1: center, rotating ---
            vkCmdBindIndexBuffer(
                f.cb, iBuf, 0, VK_INDEX_TYPE_UINT16
            );

            for (size_t i = 0; i < buildDatas.size(); ++i) {
                auto& buildData = buildDatas[i];
                auto& mesh = cubeMeshes[i];

                VkDeviceSize offset = 0;

                vkCmdBindVertexBuffers(
                    f.cb, 0, 1, &mesh.vertexBuffer, &offset
                );

                Mat4 model1 = mat4_mul(
                    mat4_translate(
                        buildData.position.x,
                        buildData.position.y,
                        buildData.position.z
                    ),
                    mat4_mul(
                        mat4_from_quaternion(buildData.rotation),
                        mat4_scale(
                            buildData.size.x,
                            buildData.size.y,
                            buildData.size.z
                        )
                    )
                );

                Mat4 mvp1 = mat4_mul(
                    proj, mat4_mul(view, model1)
                );

                vkCmdPushConstants(
                    f.cb, swap.pipelineLayout,
                    VK_SHADER_STAGE_VERTEX_BIT,
                    0, sizeof(Mat4), &mvp1
                );

                vkCmdDrawIndexed(
                    f.cb, INDEX_COUNT, 1, 0, 0, 0
                );
            }
            vkCmdBindVertexBuffers(f.cb, 0, 1, &vBuf, &off2);   // bind once
            vkCmdBindIndexBuffer(f.cb, iBuf, 0, VK_INDEX_TYPE_UINT16);

            // --- Cube 2: offset right, different rotation ---
            Mat4 model2 = mat4_mul(mat4_translate(2.0f, 0.f, 0.f),
                mat4_mul(mat4_rotate_y(t * 0.5f),
                    mat4_scale(0.5f, 1.5f, 0.5f)));
            Mat4 mvp2 = mat4_mul(proj, mat4_mul(view, model2));
            vkCmdPushConstants(f.cb, swap.pipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp2);
            vkCmdDrawIndexed(f.cb, INDEX_COUNT, 1, 0, 0, 0);
            // --- Cube 3: offset right, different rotation ---
            Mat4 model3 = mat4_mul(mat4_translate(-2.0f, 0.f, 0.f),
                mat4_mul(mat4_rotate_y(t * 0.5f),
                    mat4_rotate_x(t * 0.8f)));
            Mat4 mvp3 = mat4_mul(proj, mat4_mul(view, model3));
            vkCmdPushConstants(f.cb, swap.pipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp3);
            vkCmdDrawIndexed(f.cb, INDEX_COUNT, 1, 0, 0, 0);
            for (auto it = enemies.begin(); it != enemies.end(); ++it) {
                auto& enemy = *it;
                if (enemy.alive) {
                    enemy.deathRespawnTimer = 0.f;
                    Mat4 enemyModel = mat4_mul(
                        mat4_translate(enemy.position.x, enemy.position.y, enemy.position.z),
                        mat4_mul(
                            mat4_mul(mat4_rotate_y(enemy.yaw), mat4_rotate_x(0)),
                            mat4_scale(0.8f, 3.5f, 0.8f)
                        )
                    );
                    Mat4 enemyMvp = mat4_mul(proj, mat4_mul(view, enemyModel));
                    vkCmdPushConstants(f.cb, swap.pipelineLayout,
                        VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &enemyMvp);
                    vkCmdDrawIndexed(f.cb, INDEX_COUNT, 1, 0, 0, 0);
                }
                if (!enemy.alive) {
                    enemy.deathRespawnTimer += deltaTime;
                    if (enemy.deathRespawnTimer >= 5.f && canEnemyRespawn) {
                        enemy.deathRespawnTimer = 0.f;
                        pathfind::RespawnEnemy(world, enemy, Vec3{ static_cast<float>(random_int(-15, 15)), 8.f, static_cast<float>(random_int(-15, 15)) });
                    }
                }
            }
                
           


            vkCmdBindVertexBuffers(f.cb, 0, 1, &eBuf, &off2);   // bind once
            vkCmdBindIndexBuffer(f.cb, bBuf, 0, VK_INDEX_TYPE_UINT16);




            Mat4 ground = mat4_mul(mat4_translate(0.0f, -5.0f, 0.f),
                mat4_mul(mat4_rotate_y(t * 0.0f),
                    mat4_scale(250.5f, 0.5f, 250.5f)));
            Mat4 mvp4 = mat4_mul(proj, mat4_mul(view, ground));
            vkCmdPushConstants(f.cb, swap.pipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp4);
            vkCmdDrawIndexed(f.cb, INDEX_COUNT, 1, 0, 0, 0);
            vkCmdBindVertexBuffers(f.cb, 0, 1, &modelVBuf, &off2);
            vkCmdBindIndexBuffer(f.cb, modelIBuf, 0, VK_INDEX_TYPE_UINT16);

            for(auto it = expEffects.begin(); it != expEffects.end(); ) {
                auto& effect = *it;
                effect.duration += deltaTime * 3.5f;
                if(effect.duration > 1.f) {
                    it = expEffects.erase(it);
                    continue;
                }
				effect.size = { 2.f * effect.duration, 2.f * effect.duration, 2.f * effect.duration };//- 6.f
                Mat4 modelMat2 = mat4_translate(effect.position.x, effect.position.y - effect.size.y * 8.f , effect.position.z); // place it in world
                Mat4 mvp01 = mat4_mul(proj, mat4_mul(mat4_mul(view, modelMat2), mat4_mul(mat4_mul(mat4_rotate_y(0), mat4_rotate_z(0)), mat4_scale(effect.size.x, effect.size.y, effect.size.z))));
                vkCmdPushConstants(f.cb, swap.pipelineLayout,
                    VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp01);
                vkCmdDrawIndexed(f.cb, modelIndexCount, 1, 0, 0, 0);
                ++it;
			}
            //vkCmdBindVertexBuffers(f.cb, 0, 1, &modelVBuf2, &off);
           // vkCmdBindIndexBuffer(f.cb, modelIBuf2, 0, VK_INDEX_TYPE_UINT16);
            //if (!isDead) {
            //    float horizontalOffset5 = -65.5f * 0.01f;
            //    float verticalOffset5 = -55.5f * 0.01f;
            //    Mat4 modelMat2 = mat4_translate(position.x + dirX * 1.2f - right.x * horizontalOffset5 + up.x * verticalOffset5, position.y + dirY * 1.2f - right.y * horizontalOffset5 + up.y * verticalOffset5, position.z + dirZ * 1.2f - right.z * horizontalOffset5 + up.z * verticalOffset5); // place it in world
            //    Mat4 mvp01 = mat4_mul(proj, mat4_mul(mat4_mul(view, modelMat2), mat4_mul(mat4_mul(mat4_rotate_y(yaw + radians(90)), mat4_rotate_z(pitch)), mat4_scale(0.05f, 0.05f, 0.05f))));
            //    vkCmdPushConstants(f.cb, swap.pipelineLayout,
            //        VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp01);
            //    vkCmdDrawIndexed(f.cb, modelIndexCount2, 1, 0, 0, 0);
            //}

            vkCmdBindVertexBuffers(f.cb, 0, 1, &modelVBuf3, &off2);
            vkCmdBindIndexBuffer(f.cb, modelIBuf3, 0, VK_INDEX_TYPE_UINT16);
            Mat4 modelMat22 = mat4_translate(10, -5.f, 0); // place it in world
            Mat4 mvp012 = mat4_mul(proj, mat4_mul(mat4_mul(view, modelMat22), mat4_mul(mat4_scale(5.f, 5.f, 5.f), mat4_mul(mat4_mul(mat4_rotate_y(0), mat4_rotate_z(0)), mat4_scale(0.05f, 0.05f, 0.05f)))));
            vkCmdPushConstants(f.cb, swap.pipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp012);
            vkCmdDrawIndexed(f.cb, modelIndexCount3, 1, 0, 0, 0);
            Mat4 modelMat23 = mat4_translate(-10, -5.f, 0); // place it in world
            Mat4 mvp013 = mat4_mul(proj, mat4_mul(mat4_mul(view, modelMat23), mat4_mul(mat4_scale(5.f, 5.f, 5.f), mat4_mul(mat4_mul(mat4_rotate_y(0), mat4_rotate_z(0)), mat4_scale(0.05f, 0.05f, 0.05f)))));
            vkCmdPushConstants(f.cb, swap.pipelineLayout,
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &mvp013);
            vkCmdDrawIndexed(f.cb, modelIndexCount3, 1, 0, 0, 0);

            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();

            // Health - top left
            ImGui::SetNextWindowPos(ImVec2(1500, 10), ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0.0f);
            ImGui::Begin("Health", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground
            );
            ImGui::PushFont(bigFont);
            ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), "Ammo: %d", ammo);
            ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), "Healing Potions: %d", healingPotions);
            ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1), canEnemyRespawn ? "Enemy Respawn: On" : "Enemy Respawn: Off");
			ImGui::PopFont();
            ImGui::End();
            float healthPercent =
                std::clamp(health / 100, 0.0f, 1.0f);
            float staminaPercent =
                std::clamp(stamina / 100, 0.0f, 1.0f);

            ImGui::Begin("Player", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground);

            ImGui::TextColored(ImVec4(1, 0, 0, 1), "Health: %.0f / %.0f",
                health,
                100.0f);
            if (health > 75.f) {
                ImGui::PushStyleColor(
                    ImGuiCol_PlotHistogram,
                    ImVec4(0.1f, 0.8f, 0.1f, 1.0f)
                );
            }
            else if(health <= 75.f && health > 50.f) {
                ImGui::PushStyleColor(
                    ImGuiCol_PlotHistogram,
                    ImVec4(0.8f, 0.8f, 0.1f, 1.0f)
                );
            }
            else if (health <= 50.f && health > 25.f) {
                ImGui::PushStyleColor(
                    ImGuiCol_PlotHistogram,
                    ImVec4(0.8f, 0.5f, 0.1f, 1.0f)
                );
            }
            else if (health <= 25.f) {
                ImGui::PushStyleColor(
                    ImGuiCol_PlotHistogram,
                    ImVec4(0.8f, 0.1f, 0.1f, 1.0f)
                );
            }
           /* ImGui::PushStyleColor(
                ImGuiCol_PlotHistogram,
                ImVec4(0.1f, 0.8f, 0.1f, 1.0f)
            );*/

            ImGui::ProgressBar(
                healthPercent,
                ImVec2(300.0f, 25.0f),
                ""
            );
            ImGui::PopStyleColor();
            ImGui::TextColored(ImVec4(0, 0, 0.5f, 1), "Stamina: %.1f", stamina);
            ImGui::PushStyleColor(
                ImGuiCol_PlotHistogram,
                ImVec4(0.f, 0.f, 1.0f, 1.0f)
            );
            ImGui::ProgressBar(
                staminaPercent,
                ImVec2(300.0f, 25.0f),
                ""
            );
            ImGui::PopStyleColor();

            ImGui::End();
            if (stunTimer > 0.0f)
            {
                float alpha;

                if (stunTimer > 2.5f)
                {
                    alpha = 225.0f; // Fully opaque
                }
                else
                {
                    alpha = (stunTimer / 2.5f) * 225.0f;
                }

                ImGui::GetForegroundDrawList()->AddRectFilled(
                    ImVec2(0, 0),
                    ImGui::GetIO().DisplaySize,
                    IM_COL32(255,0,0, (int)alpha)
                );
            }
            
            
            ImGui::SetNextWindowPos(ImVec2(10, 700), ImGuiCond_Always);
            ImGui::Begin("Image Example", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground);

            ImGui::Image(
                !explosive ? (ImTextureID)initData.woodDesc.set : (ImTextureID)initData.myObjDesc3.set,
                ImVec2(225, 225)
            );

            ImGui::End();

            // Position - left side, middle
            ImGui::SetNextWindowPos(ImVec2(10, (float)swap.extent.height / 2), ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0.0f);
            ImGui::Begin("Position", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground
            );
            ImGui::TextColored(ImVec4(1, 0, 1, 1), "Position: %.1f %.1f %.1f", position.x, position.y, position.z);
            ImGui::TextColored(ImVec4(1, 1, 0, 1), "FPS: %.1f", ImGui::GetIO().Framerate);
            ImGui::TextColored(ImVec4(0, 1, 1, 1), "Cubes: %zu", physicsCubes.size());
            ImGui::TextColored(ImVec4(0, 0, 0, 1), "DistanceFromZero: %.2f", distance3D(0, 0, 0, position.x, position.y, position.z));
            ImGui::End();

            // Dead - bottom center
            ImGui::SetNextWindowPos(ImVec2((float)swap.extent.width / 2, (float)swap.extent.height / 2.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowBgAlpha(0.0f);
            ImGui::Begin("Dead", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground
            );
            if (isDead) {
                ImGui::PushFont(bigFont);
                ImGui::TextColored(ImVec4(1, 0, 0, 1), "YOU DIED");
                ImGui::PopFont();
            }

            ImGui::End();
            ImGui::SetNextWindowPos(ImVec2((float)swap.extent.width / 2, (float)swap.extent.height / 1.25f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowBgAlpha(0.0f);
            ImGui::Begin("Parry", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground
            );
            ImGui::PushFont(bigFont);
            if (parryTime > 0.f) {
                ImGui::TextColored(ImVec4(0, 1, 1, 1), "PARRYING...");
            }
            else {
                if(parryCooldown < 15.f) {
                    ImGui::TextColored(ImVec4(1, 1, 0, 1), "PARRY COOLDOWN: %.0f/15", parryCooldown);
				}
                else {
                    ImGui::TextColored(ImVec4(0, 1, 0, 1), "PARRY READY");
                }
            }
            ImGui::PopFont();

            ImGui::End();
            ImGui::SetNextWindowPos(ImVec2((float)swap.extent.width / 2, (float)swap.extent.height / 1.35f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowBgAlpha(0.0f);
            ImGui::Begin("SlowTime", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoBackground
            );
            ImGui::PushFont(bigFont);
            if (slowTime > 0.f) {
                
                ImGui::TextColored(ImVec4(0, 1, 1, 1), "SLOWMOTION...");
                
            }
            else {
                if (slowCooldown < 10.f) {
                    ImGui::TextColored(ImVec4(1, 1, 0, 1), "SLOWMOTION COOLDOWN: %.0f/10", slowCooldown);
                }
                else {
                    ImGui::TextColored(ImVec4(0, 1, 0, 1), "SLOWMOTION READY");
                }
            }
            ImGui::PopFont();
            ImGui::End();
            for (auto enemy = enemies.begin(); enemy != enemies.end(); ++enemy) {
                if (enemy->alive) {
                    Mat4 viewProjection = mat4_mul(proj, view);

                    Vec4 clip = mat4_mul_vec4(
                        viewProjection,
                        enemy->position.x,
                        enemy->position.y + 3.f,
                        enemy->position.z,
                        1.0f
                    );


                    Vec3 ndc = {
                        clip.x / clip.w,
                        clip.y / clip.w,
                        clip.z / clip.w
                    };

                    float screenX =
                        (ndc.x * 0.5f + 0.5f) * swap.extent.width;

                    float screenY =
                        (ndc.y * 0.5f + 0.5f) * swap.extent.height;
                    btVector3 btFrom(enemy->position.x, enemy->position.y + 2.f, enemy->position.z);
                    btVector3 btTo(position.x, position.y, position.z);

                    btCollisionWorld::ClosestRayResultCallback cb(btFrom, btTo);
                    world->rayTest(btFrom, btTo, cb);

                    // Hit something - only clear if it's the player capsule itself
                    const btCollisionObject* hit = cb.m_collisionObject;
                    if ((clip.w > 0.0f) && cb.hasHit() && (hit == playerBody || hit == ragdollBody || hit == enemy->body)) {
                        int hp = static_cast<int>(std::round(enemy->health));

                        std::string text = "HP: " + std::to_string(hp);

                        ImVec2 textSize = ImGui::CalcTextSize(text.c_str());

                        ImVec2 textPos(
                            screenX - textSize.x * 0.5f,
                            screenY - textSize.y
                        );
                        ImU32 healthColor;

                        if (enemy->health > 75.f) {
                            healthColor = IM_COL32(26, 204, 26, 255);
                        }
                        else if (enemy->health > 50.f) {
                            healthColor = IM_COL32(204, 204, 26, 255);
                        }
                        else if (enemy->health > 25.f) {
                            healthColor = IM_COL32(204, 128, 26, 255);
                        }
                        else {
                            healthColor = IM_COL32(204, 26, 26, 255);
                        }

                        ImGui::GetBackgroundDrawList()->AddText(
                            textPos,
                            healthColor,
                            text.c_str()
                        );
                        float iconWidth = 32.0f;
                        float iconHeight = 32.0f;

                        ImVec2 iconPos(
                            screenX - iconWidth * 0.5f,
                            screenY - iconHeight - textSize.y // stack above the HP text, adjust as needed
                        );
                        ImGui::GetBackgroundDrawList()->AddImage(
                            !enemy->isTnt ? (ImTextureID)initData.woodDesc.set : (ImTextureID)initData.myObjDesc3.set,
                            iconPos,
                            ImVec2(iconPos.x + iconWidth, iconPos.y + iconHeight)
                        );


                    }
                }
            }
            Mat4 viewProjection = mat4_mul(proj, view);

            Vec4 clip = mat4_mul_vec4(
                viewProjection,
                0,
                0.0f,
                0.0f,
                1.0f
            );


            Vec3 ndc = {
                clip.x / clip.w,
                clip.y / clip.w,
                clip.z / clip.w
            };

            float screenX =
                (ndc.x * 0.5f + 0.5f) * swap.extent.width;

            float screenY =
                (ndc.y * 0.5f + 0.5f) * swap.extent.height;
            float worldWidth = 1.0f;
            float worldHeight = 1.0f;
            float sizeScale = static_cast<float>(swap.extent.height);

            float minPixels = 1.0f;
            float maxPixels = 10000000.0f;

            float distanceFactor = sizeScale / clip.w;

            float iconWidth = worldWidth * distanceFactor;
            float iconHeight = worldHeight * distanceFactor;

            // Clamp while preserving aspect ratio: scale both axes by whichever
            // one would've been clamped first.
            if (iconWidth < minPixels || iconHeight < minPixels) {
                float clampScale = std::max(minPixels / iconWidth, minPixels / iconHeight);
                iconWidth *= clampScale;
                iconHeight *= clampScale;
            }
            if (iconWidth > maxPixels || iconHeight > maxPixels) {
                float clampScale = std::min(maxPixels / iconWidth, maxPixels / iconHeight);
                iconWidth *= clampScale;
                iconHeight *= clampScale;
            }

            float padding = 4.0f;
            ImVec2 iconPos(
                screenX - iconWidth * 0.5f,
                screenY - iconHeight - padding
            );
            if ((clip.w > 0.0f)) {
                ImGui::GetBackgroundDrawList()->AddImage(
                    (ImTextureID)initData.woodDesc.set,
                    iconPos,
                    ImVec2(iconPos.x + iconWidth, iconPos.y + iconHeight)
                );
            }
            

            ImGui::Render();
            ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), f.cb);
            vkCmdEndRenderPass(f.cb);
            vkEndCommandBuffer(f.cb);
            if (health <= 0 && !isDead && invincibilityTimer >= 1.f) {
                isDead = true;
                deathTimer = 0;
                stamina = 0.f;
                spawnRagdoll();
                // Freeze player capsule
                btVector3 lastVelocity = playerBody->getLinearVelocity();
                btTransform t;
                t.setIdentity();
                t.setOrigin(btVector3(position.x, position.y, position.z));

                // Match camera rotation — convert yaw/pitch back to quaternion
                btQuaternion camRot;
                camRot.setEulerZYX(0.0f, yaw, pitch);
                t.setRotation(camRot);

                ragdollBody->setWorldTransform(t);
                ragdollBody->getMotionState()->setWorldTransform(t);

                // Inherit player's last velocity + forward impulse
                ragdollBody->setLinearVelocity(btVector3(
                    lastVelocity.x() + dirX * 8.f,
                    lastVelocity.y() + dirY * 8.f + 3.f,
                    lastVelocity.z() + dirZ * 8.f
                ));
                playerBody->setLinearVelocity(btVector3(0, 0, 0));
                playerBody->setAngularVelocity(btVector3(0, 0, 0));
                playerBody->setActivationState(DISABLE_SIMULATION);
                playerBody->setCollisionFlags(playerBody->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);


            }



            // Submit
            Submit(f, imgIdx);

            frameIdx = (frameIdx + 1) % FRAMES;



        }

        // ------------------------------------------------------------------
        // Cleanup
        // ------------------------------------------------------------------
        SDL_free(wavData);
        SDL_DestroyAudioStream(stream);
        SDL_free(wavData3);
        SDL_DestroyAudioStream(stream2);
		
		expEffects.clear();
        CleanupAudio(audioDevice, explosionData);
        CleanupAudio(audioDevice, wavData2);
        waitIdle(device);

        for(auto it = enemies.begin(); it != enemies.end(); ++it) {
			pathfind::DestroyEnemy(world, *it);
		}
        for (auto it = buildDatas.begin(); it != buildDatas.end(); ++it) {
			DestroyBody(world, it->body);
        }
        for (auto& mesh : cubeMeshes) {
            destroyCubeMesh(device, mesh);
        }

        cubeMeshes.clear();
        PhysicsCleanupContext cleanupCtx{
            world, solver, dispatcher, config, broadphase,
             &cubeBodies, physicsCubes,
            playerBody, groundBody,
            &ragdollBody
        };
        CleanupPhysics(cleanupCtx);
		projectileTimers.clear();
        initData.destroySwap();

        destroy_tex_pipeline(device, initData.texPipe);
        destroy_tex_descriptors(device, initData.woodDesc);
        destroy_texture(device, initData.woodTex);
        cleanup(device);
        CleanupAudio(audioDevice, explosionData);
        cleanupImGui();
        internalCleanup(device, cmdPool, instance, surface);


        return 0;
	}
}