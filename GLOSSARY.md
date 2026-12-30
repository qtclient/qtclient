# qtclient

A port of CipSoft's client and launcher that other projects can extend without
forking it. These are the words for code, comments, messages and docs; the ones
under _Avoid_ are not used.

## Language

### The project

**qtclient**:
This project, and the code in it that is its own. A comment that starts with
`qtclient:` marks an **Addition**.
_Avoid_: host, stock, tip

**CipSoft**:
The company that makes Tibia, and its original client and launcher, which qtclient
follows. Short form **CIP**.
_Avoid_: Soft as a short form

**Client**:
The program that plays the game.
_Avoid_: tip client, engine (for the whole program)

**Launcher**:
The program that downloads, updates and starts the **Client**.
_Avoid_: tip launcher, updater

**CipSoft files**:
Files copied from CipSoft's own install, never edited by hand.
_Avoid_: vendor, kind-A

**Addition**:
Code or behaviour of qtclient that CipSoft's client does not have.
_Avoid_: host concern, host shim, product code

### Builds and releases

**Build**:
A built **Client** or **Launcher** that can run.
_Avoid_: tip, dist

**Bare build**:
A **Build** without **Mods**.
_Avoid_: stock, vanilla

**Release**:
What the **Launcher** reads and installs from: the published configuration,
**Packages** and assets.
_Avoid_: tip, static tip

**Package**:
One installable **Client** in a **Release** (CipSoft's word).
_Avoid_: tip package

### Extending qtclient

**Mod**:
An add-on installed next to a **Build** that changes or extends it without
changing qtclient.
_Avoid_: pack, plugin, product

**Mod API**:
The C interface through which a **Mod** and qtclient talk to each other.
_Avoid_: host API, host ABI, pack surface

**Mod SDK**:
What a **Mod** is built against: the **Mod API** and the build files around it.
_Avoid_: pack SDK

**Override**:
A **Mod**'s replacement for one of CipSoft's QML files.
_Avoid_: fork, patch
