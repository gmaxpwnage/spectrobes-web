#pragma once

#include "tasks.hpp"
#include "camera.hpp"
#include "player.hpp"
#include "message.hpp"
#include "../object_list.hpp"

namespace spectrobes::map {

enum class Pass {
    upload, input, tasks, resetGeometry, resetState, camera, field, draw,
    prepareOverlay, drawOverlay, advanceAnimations, updateModels, finishCamera, extra
};

struct Scene {
    Tasks tasks;
    Transition transition;
    Field field;
    enum class Actor { player, message };
    ObjectList<Actor> objects{2};
    Player player;
    Message message;
    CameraRig rig;
    Camera camera;
    uint32_t layers = 0;
    bool overlay = false, showLayers = false, extraPass = false;

    // Called by the player object during the field's object pass.
    template<class Host>
    void updatePlayer(Save& save, Host& host) {
        player.tick(save, field, tasks, showLayers, layers, host);
    }

    // The object list covers the two reconstructed types. The remaining
    // actors are still supplied through the field draw service.
    template<class Host>
    void updateObjects(Save& save, Host& host) {
        objects.tick([&](auto& object) {
            if (object.kind == Actor::player) {
                updatePlayer(save, host.player());
                return true;
            }
            message.topScreen = overlay;
            const bool active = message.tick(save, tasks, layers, host.dialogue());
            if (message.returned) {
                // 02099844 restores the field's display configuration.
                save.location.enter(2);
                overlay = false;
                layers &= ~12u;
                message.returned = false;
            }
            if (!active) {
                // 020997D4 refreshes triggers before moving away.
                field.scripted = rig.alternate = false;
                player.triggers.refresh(host.player());
                message.shade = 0;
                if (player.automatic) player.reverse = true;
            }
            return active;
        }, [&](auto& object) { host.drawObject(object.kind); },
           [&](auto& object) { host.releaseObject(object.kind); });
    }

    // 0209708C. Only resolve a map exit after submission. The local task
    // can change both the layer configuration and the pending exit.
    template<class Host>
    Target tick(Save& save, Host& host) {
        return frame(save, host, [&] {
            const auto event = tasks.tick(field, save, transition, showLayers, host);
            if (event != 0xffff) {
                message = {};
                message.event = event;
                objects.insert(Actor::message);
            }
        }, [&] {
            rig.update(field, host.angles());
            if (rig.build(field, overlay, host.up(), host.farZ(), camera)) host.submit(camera);
            updateObjects(save, host);
        }, [&] { return tasks.phase == Tasks::Phase::done; });
    }

    template<class Host, class Update, class View, class AtRoot>
    Target frame(Save& save, Host& host, Update update, View view, AtRoot atRoot) {
        host.run(Pass::upload);
        host.run(Pass::input);
        update();
        host.run(Pass::resetGeometry);
        host.run(Pass::resetState);
        host.run(Pass::camera);
        view();
        host.run(Pass::draw);

        constexpr uint32_t pair = (1 << 2) | (1 << 3);
        if (overlay) {
            if (showLayers) layers |= pair;
            else layers &= ~pair;
            host.run(Pass::prepareOverlay);
            host.run(Pass::drawOverlay);
        } else if (!field.scripted) layers &= ~pair;

        host.run(Pass::advanceAnimations);
        host.run(Pass::updateModels);
        host.run(Pass::finishCamera);
        if (extraPass || message.shade) {
            host.run(Pass::extra);
            message.advanceShade();
        }
        host.swapBuffers(3);
        return transition.tick(atRoot(), save, field, host);
    }
};

} // namespace spectrobes::map
