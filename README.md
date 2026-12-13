# Auto Shitty Deco

A Windows Geode editor mod for Geometry Dash 2.2091 / Geode 6.1.0.

Press the **SHITTY** button in the editor to convert the current level's decoration into deliberately crude, low-detail demon-style decoration.

## Presets

- **Shitty Slaughterhouse** — cold blue / white grid-and-brick look.
- **Shitty TS2** — red / black rough industrial look.
- **Shitty Flamewall** — ember red / orange with black accents.

## What it changes

- Replaces objects that Geometry Dash marks as decoration (when the replace setting is enabled).
- Adds simple legacy-style decorative bricks, spikes and gears around existing gameplay geometry.
- Applies a small palette to the generated decoration using separate color channels.

## What it keeps

Gameplay blocks, slopes, hazards, portals, pads, orbs, coins and existing triggers are not intentionally edited or removed. The converter only deletes objects that the game identifies as decoration.

The conversion uses normal editor object creation/deletion and can be reverted with Undo. Make a copy of the level before converting. Generated object counts are capped to avoid unexpectedly huge edits.

## Build

Pushing to the `auto-shitty-deco` branch runs the Windows Geode build workflow. Download the `Auto-Shitty-Deco-Windows` artifact from GitHub Actions.


Build workflow is installed on the default branch and listens for pushes to `auto-shitty-deco`.
