/**
 * @file main.cpp
 * @brief Entry point for The Line. The project skeleton: it shows the
 * opening picture and exits. Run from the repo root (pictures are in
 * data/art).
 */
#include <iostream>

#include "SceneKind.hpp"
#include "SceneLibrary.hpp"
#include "SceneRenderer.hpp"

int main() {
  SceneLibrary scenes;
  scenes.loadFromDirectory(
      "data/art");  // Missing art falls back to placeholders.
  std::cout << renderScene(scenes.sceneFor("desert_road", SceneKind::Outdoor),
                           1, ColourMode::Plain);
  return 0;
}
