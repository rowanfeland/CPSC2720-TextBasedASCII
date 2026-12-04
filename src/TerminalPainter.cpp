#include "TerminalPainter.hpp"

#include <cstdio>
#include <string>

#include "FrameBuffer.hpp"
#include "Rgb.hpp"

static const char* const kQuadrants[16] = {" ",
                                           "\xE2\x96\x98",
                                           "\xE2\x96\x9D",
                                           "\xE2\x96\x80",
                                           "\xE2\x96\x96",
                                           "\xE2\x96\x8C",
                                           "\xE2\x96\x9E",
                                           "\xE2\x96\x9B",
                                           "\xE2\x96\x97",
                                           "\xE2\x96\x9A",
                                           "\xE2\x96\x90",
                                           "\xE2\x96\x9C",
                                           "\xE2\x96\x84",
                                           "\xE2\x96\x99",
                                           "\xE2\x96\x9F",
                                           "\xE2\x96\x88"};

namespace {

const char kHalfBlock[] = "\xE2\x96\x80";
const char kReset[] = "\033[0m";
const char kRamp[] = " .:-=+*#%@";
const int kRampTop = 9;

int cellRows(const FrameBuffer& f) { return (f.height() + 1) / 2; }

std::string moveTo(int row, int col) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "\033[%d;%dH", row, col);
  return buf;
}

std::string colourCode(int layer, const Rgb& c) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "\033[%d;2;%d;%d;%dm", layer, c.r, c.g, c.b);
  return buf;
}

bool cellDiffers(const FrameBuffer& a, const FrameBuffer& b, int x, int row) {
  return a.get(x, 2 * row) != b.get(x, 2 * row) ||
         a.get(x, 2 * row + 1) != b.get(x, 2 * row + 1);
}

/**
 * Appends cells [from, to) of one cell row. Colour codes are sent only when
 * they change, since the terminal keeps the last colour set.
 */
void appendCells(std::string* out, const FrameBuffer& f, int row, int from,
                 int to) {
  const int kForeground = 38;
  const int kBackground = 48;
  for (int x = from; x < to; ++x) {
    const Rgb top = f.get(x, 2 * row);
    const Rgb bottom = f.get(x, 2 * row + 1);
    if (x == from || top != f.get(x - 1, 2 * row)) {
      *out += colourCode(kForeground, top);
    }
    if (x == from || bottom != f.get(x - 1, 2 * row + 1)) {
      *out += colourCode(kBackground, bottom);
    }
    *out += kHalfBlock;
  }
}

// Quadrant characters by mask: bit 0 top-left, 1 top-right, 2 bottom-left,
// 3 bottom-right (the inked, foreground quadrants).

int distance2(const Rgb& a, const Rgb& b) {
  const int dr = a.r - b.r;
  const int dg = a.g - b.g;
  const int db = a.b - b.b;
  return dr * dr + dg * dg + db * db;
}

/** The four pixels of cell (x, row) in a frame with 2 x 2 pixels per cell. */
void quadPixels(const FrameBuffer& f, int x, int row, Rgb px[4]) {
  px[0] = f.get(2 * x, 2 * row);
  px[1] = f.get(2 * x + 1, 2 * row);
  px[2] = f.get(2 * x, 2 * row + 1);
  px[3] = f.get(2 * x + 1, 2 * row + 1);
}

bool quadDiffers(const FrameBuffer& a, const FrameBuffer& b, int x, int row) {
  Rgb pa[4];
  Rgb pb[4];
  quadPixels(a, x, row, pa);
  quadPixels(b, x, row, pb);
  for (int i = 0; i < 4; ++i) {
    if (pa[i] != pb[i]) {
      return true;
    }
  }
  return false;
}

int quadColumns(const FrameBuffer& f) { return (f.width() + 1) / 2; }

/** Cells [from, to) of one row, sending colour codes only when they change. */
void appendQuads(std::string* out, const FrameBuffer& f, int row, int from,
                 int to) {
  const int kForeground = 38;
  const int kBackground = 48;
  Rgb lastFg;
  Rgb lastBg;
  for (int x = from; x < to; ++x) {
    Rgb px[4];
    quadPixels(f, x, row, px);
    Rgb fg;
    Rgb bg;
    const char* glyph = TerminalPainter::quadCell(px, &fg, &bg);
    if (x == from || fg != lastFg) {
      *out += colourCode(kForeground, fg);
      lastFg = fg;
    }
    if (glyph[0] != '\xE2' || glyph[2] != '\x88') {  // a full block needs no bg
      if (x == from || bg != lastBg) {
        *out += colourCode(kBackground, bg);
        lastBg = bg;
      }
    }
    *out += glyph;
  }
}

}  // namespace

const char* TerminalPainter::quadCell(const Rgb px[4], Rgb* fg, Rgb* bg) {
  int bestMask = 15;
  int bestError = -1;
  // The top-left pixel is always inked, so each split is tried once. The full
  // block goes first so a flat cell uses it (it needs no background colour).
  static const int kMasks[] = {15, 1, 3, 5, 7, 9, 11, 13};
  for (int mask : kMasks) {
    int n[2] = {0, 0};
    int sum[2][3] = {{0, 0, 0}, {0, 0, 0}};
    for (int i = 0; i < 4; ++i) {
      const int side = (mask >> i) & 1;
      ++n[side];
      sum[side][0] += px[i].r;
      sum[side][1] += px[i].g;
      sum[side][2] += px[i].b;
    }
    Rgb mean[2];
    for (int side = 0; side < 2; ++side) {
      if (n[side] > 0) {
        mean[side] = Rgb((sum[side][0] + n[side] / 2) / n[side],
                         (sum[side][1] + n[side] / 2) / n[side],
                         (sum[side][2] + n[side] / 2) / n[side]);
      }
    }
    int error = 0;
    for (int i = 0; i < 4; ++i) {
      error += distance2(px[i], mean[(mask >> i) & 1]);
    }
    if (bestError < 0 || error < bestError) {
      bestError = error;
      bestMask = mask;
      *fg = mean[1];
      *bg = n[0] > 0 ? mean[0] : mean[1];
    }
  }
  return kQuadrants[bestMask];
}

std::string TerminalPainter::paintQuadFull(const FrameBuffer& frame,
                                           int topRow) {
  std::string out;
  for (int row = 0; row < cellRows(frame); ++row) {
    out += moveTo(topRow + row, 1);
    appendQuads(&out, frame, row, 0, quadColumns(frame));
    out += kReset;
  }
  return out;
}

std::string TerminalPainter::paintQuadDiff(const FrameBuffer& prev,
                                           const FrameBuffer& next,
                                           int topRow) {
  if (prev.width() != next.width() || prev.height() != next.height()) {
    return paintQuadFull(next, topRow);
  }
  std::string out;
  const int cols = quadColumns(next);
  for (int row = 0; row < cellRows(next); ++row) {
    int x = 0;
    while (x < cols) {
      if (!quadDiffers(prev, next, x, row)) {
        ++x;
        continue;
      }
      int end = x;
      while (end < cols && quadDiffers(prev, next, end, row)) {
        ++end;
      }
      out += moveTo(topRow + row, x + 1);
      appendQuads(&out, next, row, x, end);
      x = end;
    }
  }
  if (!out.empty()) {
    out += kReset;
  }
  return out;
}

std::string TerminalPainter::paintFull(const FrameBuffer& frame, int topRow) {
  std::string out;
  for (int row = 0; row < cellRows(frame); ++row) {
    out += moveTo(topRow + row, 1);
    appendCells(&out, frame, row, 0, frame.width());
    out += kReset;
  }
  return out;
}

std::string TerminalPainter::paintDiff(const FrameBuffer& prev,
                                       const FrameBuffer& next, int topRow) {
  if (prev.width() != next.width() || prev.height() != next.height()) {
    return paintFull(next, topRow);
  }
  std::string out;
  for (int row = 0; row < cellRows(next); ++row) {
    int x = 0;
    while (x < next.width()) {
      if (!cellDiffers(prev, next, x, row)) {
        ++x;
        continue;
      }
      int end = x;
      while (end < next.width() && cellDiffers(prev, next, end, row)) {
        ++end;
      }
      out += moveTo(topRow + row, x + 1);
      appendCells(&out, next, row, x, end);
      x = end;
    }
  }
  if (!out.empty()) {
    out += kReset;
  }
  return out;
}

std::string TerminalPainter::paintPlain(const FrameBuffer& frame) {
  std::string out;
  for (int row = 0; row < cellRows(frame); ++row) {
    for (int x = 0; x < frame.width(); ++x) {
      const Rgb a = frame.get(x, 2 * row);
      const Rgb b = frame.get(x, 2 * row + 1);
      const int lum = (a.r * 3 + a.g * 6 + a.b + b.r * 3 + b.g * 6 + b.b) / 20;
      out += kRamp[lum * kRampTop / 255];
    }
    out += '\n';
  }
  return out;
}
