# The UI at 3/2 on the Waveshare ESP32-S3-Touch-LCD-7: puts
# src/ui/ui_scale_shim.h in front of every source in src/ui and src/app, which
# scales every coordinate and font they hand LVGL. Not src/services: a label
# for the label printer is rendered at its real size whatever the panel.
# Only the waveshare-s3-lcd7 environment runs this script.
import os

Import("env")

SHIM = os.path.join(env.subst("$PROJECT_SRC_DIR"), "ui", "ui_scale_shim.h")


def ui_scale(env, node):
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + ["-include", SHIM])


env.AddBuildMiddleware(ui_scale, "*/src/ui/*")
env.AddBuildMiddleware(ui_scale, "*/src/app/*")
