/**
 * @file TerminalPainter.hpp
 * @brief Turns a FrameBuffer into terminal output with 24-bit colour: two
 * pixels per cell (upper-half block), four pixels per cell (quadrant blocks),
 * or plain density characters.
 */
#ifndef TERMINALPAINTER_HPP_INCLUDED
#define TERMINALPAINTER_HPP_INCLUDED

#include <string>

#include "FrameBuffer.hpp"

/** @brief Builds escape-code strings for frames. Writes nothing itself. */
class TerminalPainter {
 public:
  /**
   * @brief Every cell of the frame, starting at terminal row topRow (1-based).
   * Each cell row starts with a cursor move, so it does not depend on wrapping.
   */
  static std::string paintFull(const FrameBuffer& frame, int topRow);

  /**
   * @brief Only the cells that differ from prev. If the sizes differ, the
   * whole frame is painted. Returns "" when nothing changed.
   */
  static std::string paintDiff(const FrameBuffer& prev, const FrameBuffer& next,
                               int topRow);

  /** @brief Density characters (" .:-=+*#%@"), one per cell, no escape codes.
   */
  static std::string paintPlain(const FrameBuffer& frame);

  /**
   * @brief Like paintFull, but each cell shows a 2 x 2 block of pixels (so
   * the frame is twice as wide as the terminal), using quadrant block
   * characters in the two colours that best match the four pixels.
   */
  static std::string paintQuadFull(const FrameBuffer& frame, int topRow);

  /** @brief Like paintDiff, for 2 x 2 cells. */
  static std::string paintQuadDiff(const FrameBuffer& prev,
                                   const FrameBuffer& next, int topRow);

  /**
   * @brief Picks the character for one 2 x 2 cell. px is top-left, top-right,
   * bottom-left, bottom-right. Sets fg (the character's inked quadrants) and
   * bg (the rest) to the two colours that match the pixels best.
   * @return The UTF-8 quadrant character.
   */
  static const char* quadCell(const Rgb px[4], Rgb* fg, Rgb* bg);
};

#endif  // TERMINALPAINTER_HPP_INCLUDED
