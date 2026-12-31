# Gives src/ its version. The release build sets DECK_VERSION; any other build is <VERSION>.0,
# so a deck flashed from a checkout is offered the newest release.
import os

Import("env", "projenv")

version = os.environ.get("DECK_VERSION")
if not version:
    with open(os.path.join(env.subst("$PROJECT_DIR"), "VERSION")) as f:
        version = f.read().strip() + ".0"
print("Companion Deck version", version)
projenv.Append(CPPDEFINES=[("DECK_VERSION", env.StringifyMacro(version))])
