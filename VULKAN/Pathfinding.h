#pragma once
// ============================================================================
// PathfindingEnemy.h
// ============================================================================

#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <algorithm>
#include <btBulletDynamicsCommon.h>
#include "GLM.h"
struct buildData {
    Vec3 position;
    btQuaternion rotation;
    Vec3 size;
    Vec3 color;
    btRigidBody* body = nullptr;
};

namespace pathfind {

    constexpr float GRID_MIN_X = -125.f;
    constexpr float GRID_MAX_X = 125.f;
    constexpr float GRID_MIN_Z = -125.f;
    constexpr float GRID_MAX_Z = 125.f;
    constexpr float CELL_SIZE = 2.0f;
    constexpr int   GRID_W = int((GRID_MAX_X - GRID_MIN_X) / CELL_SIZE) + 1;
    constexpr int   GRID_H = int((GRID_MAX_Z - GRID_MIN_Z) / CELL_SIZE) + 1;

    struct GridCoord {
        int x, z;
        bool operator==(const GridCoord& o) const { return x == o.x && z == o.z; }
    };
    struct GridCoordHash {
        size_t operator()(const GridCoord& c) const {
            return std::hash<int>()(c.x) ^ (std::hash<int>()(c.z) << 16);
        }
    };

    inline std::vector<bool> g_blocked;

    inline int  CellIndex(int x, int z) { return z * GRID_W + x; }
    inline bool InBounds(int x, int z) { return x >= 0 && x < GRID_W && z >= 0 && z < GRID_H; }

    inline GridCoord WorldToGrid(float x, float z) {
        int gx = (int)std::floor((x - GRID_MIN_X) / CELL_SIZE);
        int gz = (int)std::floor((z - GRID_MIN_Z) / CELL_SIZE);
        gx = std::clamp(gx, 0, GRID_W - 1);
        gz = std::clamp(gz, 0, GRID_H - 1);
        return { gx, gz };
    }

    inline Vec3 GridToWorld(int gx, int gz, float y) {
        return {
            GRID_MIN_X + (gx + 0.5f) * CELL_SIZE,
            y,
            GRID_MIN_Z + (gz + 0.5f) * CELL_SIZE
        };
    }

    inline void AddStaticObstacleAABB(Vec3 center, Vec3 half) {
        float minX = center.x - half.x, maxX = center.x + half.x;
        float minZ = center.z - half.z, maxZ = center.z + half.z;
        GridCoord lo = WorldToGrid(minX, minZ);
        GridCoord hi = WorldToGrid(maxX, maxZ);
        for (int gz = lo.z; gz <= hi.z; ++gz)
            for (int gx = lo.x; gx <= hi.x; ++gx)
                if (InBounds(gx, gz)) g_blocked[CellIndex(gx, gz)] = true;
    }

    inline void BuildNavGrid(const std::vector<buildData>& buildDatas) {
        g_blocked.assign(GRID_W * GRID_H, false);
        for (auto it = buildDatas.begin(); it != buildDatas.end(); ++it) {
            AddStaticObstacleAABB(it->position, { (it->size.x * 0.5f) - 0.51f, (it->size.y * 0.5f) - 0.51f, (it->size.z * 0.5f) - 0.51f });
        }
        /*AddStaticObstacleAABB({ 50.f, 35.f, 50.f }, { 50.f, 50.f, 1.f });
        AddStaticObstacleAABB({ 100.f, 35.f, 1.f }, { 1.f, 50.f, 50.f });*/
        // Add more obstacles here:
        // AddStaticObstacleAABB({ centerX, centerY, centerZ }, { halfX, halfY, halfZ });
    }

    // ---------------------------------------------------------------------------
    // A* search
    // ---------------------------------------------------------------------------
    struct Node {
        float g = 0, h = 0;
        GridCoord parent{ -1, -1 };
        bool hasParent = false;
        float f() const { return g + h; }
    };

    struct NodeQueueCompare {
        bool operator()(const std::pair<float, GridCoord>& a,
            const std::pair<float, GridCoord>& b) const {
            return a.first > b.first;
        }
    };

    inline float Heuristic(GridCoord a, GridCoord b) {
        float dx = float(a.x - b.x), dz = float(a.z - b.z);
        return std::sqrt(dx * dx + dz * dz);
    }

    inline std::vector<Vec3> FindPath(Vec3 startWorld, Vec3 goalWorld, float yLevel) {
        if (g_blocked.empty()) return {};

        GridCoord start = WorldToGrid(startWorld.x, startWorld.z);
        GridCoord goal = WorldToGrid(goalWorld.x, goalWorld.z);

        if (g_blocked[CellIndex(goal.x, goal.z)]) return {};

        std::unordered_map<GridCoord, Node, GridCoordHash> nodes;
        std::priority_queue<std::pair<float, GridCoord>,
            std::vector<std::pair<float, GridCoord>>,
            NodeQueueCompare> open;

        Node startNode;
        startNode.g = 0;
        startNode.h = Heuristic(start, goal);
        nodes[start] = startNode;
        open.push({ startNode.f(), start });

        std::unordered_set<GridCoord, GridCoordHash> closed;

        static const int dx[8] = { 1,-1, 0, 0, 1, 1,-1,-1 };
        static const int dz[8] = { 0, 0, 1,-1, 1,-1, 1,-1 };

        bool found = false;
        int iterations = 0;
        const int maxIterations = GRID_W * GRID_H;

        while (!open.empty() && iterations++ < maxIterations) {
            GridCoord current = open.top().second;
            open.pop();

            if (closed.count(current)) continue;
            closed.insert(current);

            if (current == goal) { found = true; break; }

            Node currentNode = nodes[current];

            for (int i = 0; i < 8; ++i) {
                GridCoord next{ current.x + dx[i], current.z + dz[i] };
                if (!InBounds(next.x, next.z)) continue;
                if (g_blocked[CellIndex(next.x, next.z)]) continue;
                if (closed.count(next)) continue;

                if (dx[i] != 0 && dz[i] != 0) {
                    if (g_blocked[CellIndex(current.x + dx[i], current.z)] ||
                        g_blocked[CellIndex(current.x, current.z + dz[i])])
                        continue;
                }

                float stepCost = (dx[i] != 0 && dz[i] != 0) ? 1.41421356f : 1.0f;
                float tentativeG = currentNode.g + stepCost;

                auto it = nodes.find(next);
                if (it == nodes.end() || tentativeG < it->second.g) {
                    Node n;
                    n.g = tentativeG;
                    n.h = Heuristic(next, goal);
                    n.parent = current;
                    n.hasParent = true;
                    nodes[next] = n;
                    open.push({ n.f(), next });
                }
            }
        }

        if (!found) return {};

        std::vector<Vec3> path;
        GridCoord cur = goal;
        while (true) {
            path.push_back(GridToWorld(cur.x, cur.z, yLevel));
            auto it = nodes.find(cur);
            if (it == nodes.end() || !it->second.hasParent) break;
            cur = it->second.parent;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    // ---------------------------------------------------------------------------
    // Enemy
    // ---------------------------------------------------------------------------
    struct Enemy {
        Vec3 position{};
        btRigidBody* body = nullptr;
        std::vector<Vec3> path;
        size_t waypointIndex = 0;
        float repathTimer = 0.f;
        float repathInterval = 0.5f;
        float moveSpeed = 3.0f;
        float waypointReachDist = 0.75f;
        float deathRespawnTimer;
        float knockbackTime = 0.0f;
        float shootWaitTime = 0.35f;

        float yaw = 0.f;
        float pitch = 0.f;

        float health = 100.f;
        bool  alive = true;

        // Throwing ability - set canThrow = true to enable.
        // throwInterval controls how often (seconds) a cube is thrown.
        // throwSpeed controls how fast the projectile is launched.
        // projectiles holds all live thrown bodies so they can be
        // cleaned up when they fall off the level or the enemy dies.
        bool  canThrow = false;
        float throwTimer = 0.f;
        float throwInterval = 3.0f;
        float throwSpeed = 15.0f;
        // Set to true by UpdateEnemyAI when the throw timer fires.
        // main.cpp reads this, spawns the cube into physicsCubes, then resets it.
        bool  throwReady = false;
		bool isTnt = false;
    };

    inline Enemy SpawnEnemy(btDiscreteDynamicsWorld* world, Vec3 startPos) {
        Enemy e;
        e.position = startPos;

        btCollisionShape* shape = new btCapsuleShape(0.2f, 2.5f);
        btTransform t;
        t.setIdentity();
        t.setOrigin(btVector3(startPos.x, startPos.y, startPos.z));

        btVector3 inertia(0, 0, 0);
        btScalar mass = 1.0f;
        shape->calculateLocalInertia(mass, inertia);

        btDefaultMotionState* motion = new btDefaultMotionState(t);
        btRigidBody::btRigidBodyConstructionInfo ci(mass, motion, shape, inertia);

        e.body = new btRigidBody(ci);
        e.body->setAngularFactor(btVector3(0, 0, 0));
        e.body->setFriction(0.5f);
        e.body->setRestitution(0.f);
        e.body->setActivationState(DISABLE_DEACTIVATION);
        e.body->setUserPointer((void*)(uintptr_t)2);
        world->addRigidBody(e.body);

        return e;
    }

    // Hard destroy — use only on shutdown. For gameplay death use DamageEnemy.
    inline void DestroyEnemy(btDiscreteDynamicsWorld* world, Enemy& e) {
        e.alive = false;
        if (!e.body) return;
        world->removeRigidBody(e.body);
        delete e.body->getMotionState();
        delete e.body->getCollisionShape();
        delete e.body;
        e.body = nullptr;
    }

    // Damages and on death DISABLES (not frees) the body so RespawnEnemy can reuse it.
    inline bool DamageEnemy(btDiscreteDynamicsWorld* world, Enemy& e, float amount) {
        if (!e.alive) return false;
        e.health -= amount;
        if (e.health <= 0.f) {
            e.health = 0.f;
            e.alive = false;
            e.path.clear();
            e.waypointIndex = 0;
            e.throwReady = false;
            if (e.body) {
                e.body->setLinearVelocity(btVector3(0, 0, 0));
                e.body->setAngularVelocity(btVector3(0, 0, 0));
                e.body->setCollisionFlags(
                    e.body->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);
                e.body->setActivationState(DISABLE_SIMULATION);
                world->removeRigidBody(e.body);
            }
            return true;
        }
        return false;
    }

    // Re-enables the enemy at a new position. Cheap — no allocation.
    inline void RespawnEnemy(btDiscreteDynamicsWorld* world, Enemy& e,
        Vec3 spawnPos, float fullHealth = 100.f) {
        if (!e.body) return;
        e.throwTimer = 0.f;
        e.throwReady = false;
        e.health = fullHealth;
        e.alive = true;
        e.path.clear();
        e.waypointIndex = 0;
        e.repathTimer = 0.f;
        e.yaw = 0.f;
        e.pitch = 0.f;

        btTransform t;
        t.setIdentity();
        t.setOrigin(btVector3(spawnPos.x, spawnPos.y, spawnPos.z));
        e.body->setWorldTransform(t);
        e.body->getMotionState()->setWorldTransform(t);
        e.body->setLinearVelocity(btVector3(0, 0, 0));
        e.body->setAngularVelocity(btVector3(0, 0, 0));

        e.body->setCollisionFlags(
            e.body->getCollisionFlags() & ~btCollisionObject::CF_NO_CONTACT_RESPONSE);
        e.body->setActivationState(DISABLE_DEACTIVATION);
        world->addRigidBody(e.body);
    }

    // Returns true if the enemy has an unobstructed straight line to the player.
    // Casts a ray from `from` to `to`, ignoring the enemy's own body and the
    // player's body — if nothing else is hit, the path is clear.
    inline bool HasLineOfSight(btDiscreteDynamicsWorld* world,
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

    inline void UpdateEnemyAI(Enemy& e, Vec3 playerPos, btRigidBody* playerBody,
        float deltaTime, btDiscreteDynamicsWorld* world) {
        if (!e.alive || !e.body) return;

        

        btTransform t;
        e.body->getMotionState()->getWorldTransform(t);
        btVector3 origin = t.getOrigin();
        e.position = { origin.x(), origin.y(), origin.z() };

        // Face the player
        {
            float dx = playerPos.x - e.position.x;
            float dy = playerPos.y - e.position.y;
            float dz = playerPos.z - e.position.z;
            float len = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (len > 0.0001f) {
                dx /= len; dy /= len; dz /= len;
                e.yaw = atan2f(dx, dz);
                e.pitch = asinf(std::clamp(dy, -1.0f, 1.0f));
            }
        }

        btVector3 currentVel = e.body->getLinearVelocity();
        btVector3 desiredVel(0, currentVel.y(), 0);

        bool los = HasLineOfSight(world, e.body, playerBody, e.position, playerPos);

        if (los) {
            // Clear line of sight — run straight at the player, no pathfinding needed.
            // Reset the repath timer so a fresh path is ready the moment LOS breaks.
            e.repathTimer = 0.f;
            e.path.clear();
            e.waypointIndex = 0;

            float dx = playerPos.x - e.position.x;
            float dz = playerPos.z - e.position.z;
            float dist = std::sqrt(dx * dx + dz * dz);
            if (dist > 0.1f) {
                desiredVel.setX((dx / dist) * e.moveSpeed);
                desiredVel.setZ((dz / dist) * e.moveSpeed);
            }
        }
        else {
            // LOS blocked — use A* to route around the obstacle
            e.repathTimer += deltaTime;
            if (e.repathTimer >= e.repathInterval) {
                e.repathTimer = 0.f;
                std::vector<Vec3> newPath = FindPath(e.position, playerPos, e.position.y);
                if (!newPath.empty()) {
                    e.path = std::move(newPath);
                    e.waypointIndex = 0;
                }
            }

            if (e.waypointIndex < e.path.size()) {
                Vec3 target = e.path[e.waypointIndex];
                float dx = target.x - e.position.x;
                float dz = target.z - e.position.z;
                float dist = std::sqrt(dx * dx + dz * dz);

                if (dist < e.waypointReachDist) {
                    ++e.waypointIndex;
                }
                else {
                    desiredVel.setX((dx / dist) * e.moveSpeed);
                    desiredVel.setZ((dz / dist) * e.moveSpeed);
                }
            }
            else {
                // Path exhausted - steer directly until next repath fires
                float dx = playerPos.x - e.position.x;
                float dz = playerPos.z - e.position.z;
                float dist = std::sqrt(dx * dx + dz * dz);
                if (dist > 0.1f) {
                    desiredVel.setX((dx / dist) * e.moveSpeed);
                    desiredVel.setZ((dz / dist) * e.moveSpeed);
                }
            }
        }
        if (e.knockbackTime > 0.0f)
        {
            e.knockbackTime -= deltaTime;
            return;
        }
        e.body->setLinearVelocity(desiredVel);

        // ---- Throwing -------------------------------------------------------
        // The header only advances the timer and sets throwReady = true.
        // Actual spawning happens in main.cpp so the projectile can be added
        // to physicsCubes (and therefore rendered + collision detected there).
        if (e.canThrow) {
            e.throwTimer += deltaTime;
            if (e.throwTimer >= e.throwInterval) {
                e.throwTimer = 0.f;
                e.throwReady = true; // main.cpp picks this up and spawns the cube
            }
        }
        // ---------------------------------------------------------------------
    }

} // namespace pathfind