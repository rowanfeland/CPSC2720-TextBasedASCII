#include <gtest/gtest.h>

#include <string>

#include "FrameBuffer.hpp"
#include "Rgb.hpp"
#include "TerminalPainter.hpp"

namespace {

const char kHalfBlock[] = "\xE2\x96\x80";

int count(const std::string& s, const std::string& what) {
  int n = 0;
  for (std::string::size_type at = s.find(what); at != std::string::npos;
       at = s.find(what, at + what.size())) {
    ++n;
  }
  return n;
}

}  // namespace

TEST(TerminalPainterTest, FullUsesHalfBlocks) {
  FrameBuffer fb(2, 2);
  fb.set(0, 0, Rgb(255, 0, 0));
  fb.set(0, 1, Rgb(0, 0, 255));
  const std::string out = TerminalPainter::paintFull(fb, 1);
  EXPECT_EQ(2, count(out, kHalfBlock));
  EXPECT_NE(std::string::npos, out.find("\033[38;2;255;0;0m"));
  EXPECT_NE(std::string::npos, out.find("\033[48;2;0;0;255m"));
  EXPECT_EQ(0u, out.find("\033[1;1H"));
}

TEST(TerminalPainterTest, DiffEmptyWhenSame) {
  FrameBuffer a(4, 4);
  FrameBuffer b(4, 4);
  EXPECT_EQ("", TerminalPainter::paintDiff(a, b, 1));
}

TEST(TerminalPainterTest, DiffOnlyChanged) {
  FrameBuffer a(4, 4);
  FrameBuffer b(4, 4);
  b.set(2, 3, Rgb(9, 9, 9));  // bottom half of cell row 1, column 2
  const std::string out = TerminalPainter::paintDiff(a, b, 1);
  EXPECT_EQ(1, count(out, kHalfBlock));
  EXPECT_EQ(1, count(out, "H"));
  EXPECT_NE(std::string::npos, out.find("\033[2;3H"));
}

TEST(TerminalPainterTest, DiffSizeChangeRepaintsAll) {
  FrameBuffer a(2, 2);
  FrameBuffer b(3, 2);
  EXPECT_EQ(TerminalPainter::paintFull(b, 1),
            TerminalPainter::paintDiff(a, b, 1));
}

TEST(TerminalPainterTest, PlainNoEscapes) {
  FrameBuffer fb(3, 4);
  fb.fill(Rgb(255, 255, 255));
  fb.set(0, 0, Rgb(0, 0, 0));
  fb.set(0, 1, Rgb(0, 0, 0));
  const std::string out = TerminalPainter::paintPlain(fb);
  EXPECT_EQ(std::string::npos, out.find('\033'));
  EXPECT_EQ(" @@\n@@@\n", out);
}

TEST(TerminalPainterTest, RepeatedColoursNotResent) {
  FrameBuffer fb(6, 2);
  fb.fill(Rgb(10, 20, 30));
  const std::string out = TerminalPainter::paintFull(fb, 1);
  EXPECT_EQ(6, count(out, kHalfBlock));
  EXPECT_EQ(1, count(out, "\033[38;2;"));
  EXPECT_EQ(1, count(out, "\033[48;2;"));
}

TEST(TerminalPainterTest, ColourResentAfterCursorMove) {
  FrameBuffer a(6, 4);
  FrameBuffer b(6, 4);
  b.fill(Rgb(10, 20, 30));
  const std::string out = TerminalPainter::paintDiff(a, b, 1);
  EXPECT_EQ(2, count(out, "\033[38;2;"));  // once per cell row
}

TEST(TerminalPainterTest, OddHeightPads) {
  FrameBuffer fb(1, 3);
  const std::string out = TerminalPainter::paintFull(fb, 1);
  EXPECT_EQ(2, count(out, kHalfBlock));
}

TEST(TerminalPainterTest, QuadCellPicksTheBestSplit) {
  const Rgb red(200, 0, 0);
  const Rgb blue(0, 0, 200);
  Rgb fg;
  Rgb bg;
  // Left column red, right column blue: the left-half block.
  const Rgb left[4] = {red, blue, red, blue};
  EXPECT_EQ(std::string("\xE2\x96\x8C"),
            TerminalPainter::quadCell(left, &fg, &bg));
  EXPECT_TRUE(fg == red);
  EXPECT_TRUE(bg == blue);
  // Only the top-left differs: the top-left quadrant.
  const Rgb corner[4] = {red, blue, blue, blue};
  EXPECT_EQ(std::string("\xE2\x96\x98"),
            TerminalPainter::quadCell(corner, &fg, &bg));
  // Diagonal.
  const Rgb diag[4] = {red, blue, blue, red};
  EXPECT_EQ(std::string("\xE2\x96\x9A"),
            TerminalPainter::quadCell(diag, &fg, &bg));
  // Top-left is always the inked colour, so "all but top-left" inverts.
  const Rgb three[4] = {blue, red, red, red};
  EXPECT_EQ(std::string("\xE2\x96\x98"),
            TerminalPainter::quadCell(three, &fg, &bg));
  EXPECT_TRUE(fg == blue);
  EXPECT_TRUE(bg == red);
  // One colour: a full block.
  const Rgb flat[4] = {red, red, red, red};
  EXPECT_EQ(std::string("\xE2\x96\x88"),
            TerminalPainter::quadCell(flat, &fg, &bg));
  EXPECT_TRUE(fg == red);
  // Three colours: the two nearest share a side.
  const Rgb mixed[4] = {Rgb(0, 0, 0), Rgb(10, 10, 10), Rgb(250, 250, 250),
                        Rgb(240, 240, 240)};
  EXPECT_EQ(std::string("\xE2\x96\x80"),
            TerminalPainter::quadCell(mixed, &fg, &bg));
  EXPECT_TRUE(fg == Rgb(5, 5, 5));
}

TEST(TerminalPainterTest, QuadPaintsOneCellPerTwoColumns) {
  FrameBuffer f(4, 2);
  f.fill(Rgb(10, 20, 30));
  f.set(2, 0, Rgb(200, 0, 0));
  const std::string out = TerminalPainter::paintQuadFull(f, 3);
  EXPECT_NE(std::string::npos, out.find("\033[3;1H"));
  EXPECT_NE(std::string::npos, out.find("\xE2\x96\x88"));  // first cell is flat
  EXPECT_NE(std::string::npos,
            out.find("\xE2\x96\x98"));  // second: top-left red
  EXPECT_NE(std::string::npos, out.find("\033[38;2;200;0;0m"));
}

TEST(TerminalPainterTest, QuadDiffOnlyChangedCells) {
  FrameBuffer a(8, 4);
  a.fill(Rgb(1, 2, 3));
  FrameBuffer b = a;
  EXPECT_EQ("", TerminalPainter::paintQuadDiff(a, b, 1));
  b.set(5, 3, Rgb(90, 90, 90));  // cell column 2 (0-based), cell row 1
  const std::string out = TerminalPainter::paintQuadDiff(a, b, 1);
  EXPECT_NE(std::string::npos, out.find("\033[2;3H"));
  EXPECT_EQ(std::string::npos, out.find("\033[1;1H"));
  // A size change repaints everything.
  FrameBuffer c(6, 4);
  EXPECT_NE(std::string::npos,
            TerminalPainter::paintQuadDiff(a, c, 1).find("\033[1;1H"));
}

TEST(TerminalPainterTest, QuadSkipsRepeatedColours) {
  FrameBuffer f(8, 2);
  f.fill(Rgb(7, 7, 7));
  for (int x = 0; x < 8; x += 2) {
    f.set(x, 0, Rgb(200, 100, 0));  // every cell: top-left orange on grey
  }
  const std::string out = TerminalPainter::paintQuadFull(f, 1);
  std::string::size_type count = 0;
  for (std::string::size_type at = out.find("38;2;200;100;0");
       at != std::string::npos; at = out.find("38;2;200;100;0", at + 1)) {
    ++count;
  }
  EXPECT_EQ(1u, count);
}
