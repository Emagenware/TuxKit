import St from 'gi://St';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

const TUXKIT_STATE_PATH = GLib.build_filenamev([
    GLib.get_user_runtime_dir(),
    'tuxkit',
    'state.ini',
]);

class TuxKitBackgroundLayer {
    constructor() {
        this._actors = [];
        this._timeout = 0;
    }

    enable() {
        this._rebuildActors();
        this._timeout = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 1, () => {
            this._syncState();
            return GLib.SOURCE_CONTINUE;
        });
    }

    disable() {
        if (this._timeout) {
            GLib.Source.remove(this._timeout);
            this._timeout = 0;
        }
        for (const actor of this._actors) {
            actor.destroy();
        }
        this._actors = [];
    }

    _rebuildActors() {
        for (const actor of this._actors) {
            actor.destroy();
        }
        this._actors = [];

        for (const monitor of Main.layoutManager.monitors) {
            const actor = new St.Widget({
                style_class: 'tuxkit-background-layer',
                reactive: false,
                x: monitor.x,
                y: monitor.y,
                width: monitor.width,
                height: monitor.height,
            });
            actor.set_clip(0, 0, monitor.width, monitor.height);
            Main.layoutManager._backgroundGroup.add_child(actor);
            this._actors.push(actor);
        }
        this._syncState();
    }

    _syncState() {
        const file = Gio.File.new_for_path(TUXKIT_STATE_PATH);
        if (!file.query_exists(null)) {
            return;
        }

        try {
            const [ok, bytes] = file.load_contents(null);
            if (!ok) {
                return;
            }
            const text = new TextDecoder().decode(bytes);
            const imageMatch = text.match(/^image=(.+)$/m);
            const dimMatch = text.match(/^dim=([0-9.]+)$/m);
            const imagePath = imageMatch ? imageMatch[1].trim() : '';
            const dim = dimMatch ? Math.max(0, Math.min(0.85, Number(dimMatch[1]))) : 0.0;
            const imageUri = imagePath.length > 0
                ? GLib.filename_to_uri(imagePath, null)
                : '';

            for (const actor of this._actors) {
                actor.style = imageUri.length > 0
                    ? `background-image: url("${imageUri}"); background-size: cover; background-position: center; box-shadow: inset 0 0 0 9999px rgba(0, 0, 0, ${dim});`
                    : `background-color: rgba(0, 0, 0, ${dim});`;
            }
        } catch (error) {
            log(`TuxKit state sync failed: ${error}`);
        }
    }
}

export default class TuxKitExtension {
    enable() {
        this._layer = new TuxKitBackgroundLayer();
        this._layer.enable();
    }

    disable() {
        this._layer?.disable();
        this._layer = null;
    }
}
