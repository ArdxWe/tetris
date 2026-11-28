#include "game_view.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>

#include "board.h"
#include "game.h"
#include "piece.h"
#include "window_icon.h"

namespace blockfall {
namespace {

constexpr float kDefaultWindowScale = 1.5f;
constexpr int kWindowMargin = 64;
constexpr int kIconSize = 32;
constexpr int kCellSize = 26;
constexpr int kBoardX = 24;
constexpr int kBoardY = 48;
constexpr int kBoardWidth = Board::kWidth * kCellSize;
constexpr int kBoardHeight = Board::kHeight * kCellSize;
constexpr int kPanelX = kBoardX + kBoardWidth + 23;
constexpr int kPanelWidth = 189;
constexpr float kPanelTextX = kPanelX + 16;
constexpr float kControlsY = kBoardY + kBoardHeight - 144;
constexpr float kBoardCenterX = kBoardX + kBoardWidth / 2.0f;
constexpr float kOverlayY = kBoardY + kBoardHeight / 2.0f - 49;
constexpr int kLayoutWidth = kPanelX + kPanelWidth + 24;
constexpr int kLayoutHeight = kBoardY + kBoardHeight + 12;
constexpr SDL_Color kBackground{14, 19, 27, 255};
constexpr SDL_Color kPanel{24, 32, 44, 255};
constexpr SDL_Color kText{237, 242, 250, 255};
constexpr SDL_Color kMuted{168, 184, 205, 255};
constexpr std::array<SDL_Color, 8> kPieceColors = {{
    {19, 26, 36, 255},
    {68, 205, 217, 255},
    {105, 139, 251, 255},
    {247, 160, 79, 255},
    {248, 210, 94, 255},
    {113, 214, 139, 255},
    {191, 139, 243, 255},
    {248, 114, 134, 255},
}};

void SetColor(SDL_Renderer* renderer, SDL_Color color) {
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

void Fill(SDL_Renderer* renderer, SDL_FRect rect, SDL_Color color) {
  SetColor(renderer, color);
  SDL_RenderFillRect(renderer, &rect);
}

void DrawCell(SDL_Renderer* renderer, float x, float y, Piece::Kind kind) {
  const auto color = kPieceColors[static_cast<std::size_t>(kind)];
  Fill(renderer, {x, y, kCellSize - 2, kCellSize - 2}, color);
  if (kind != Piece::Kind::kEmpty) {
    Fill(renderer, {x + 1, y + 1, kCellSize - 4, 2}, {255, 255, 255, 115});
  }
}

void DrawClearEffect(SDL_Renderer* renderer, int column, float x, float y,
                     float progress) {
  const float sweep_x = progress * (Board::kWidth + 4) - 2;
  const float glow = std::max(0.0f, 1.0f - std::abs(column - sweep_x) / 2.5f);
  const float flash = std::max(0.0f, 1.0f - progress * 4.0f);
  const float fade = std::clamp((progress - 0.30f) / 0.70f, 0.0f, 1.0f);
  const SDL_FRect cell{x, y, kCellSize - 2, kCellSize - 2};
  Fill(renderer, cell,
       {226, 251, 255, static_cast<Uint8>(80 * flash + 175 * glow)});
  Fill(renderer, cell,
       {kPanel.r, kPanel.g, kPanel.b, static_cast<Uint8>(255 * fade)});
}

void DrawPiece(SDL_Renderer* renderer, const Piece& piece, float origin_x,
               float origin_y) {
  for (const auto [x, y] : piece.Cells()) {
    DrawCell(renderer, origin_x + x * kCellSize, origin_y + y * kCellSize,
             piece.kind());
  }
}

void SetWindowIcon(SDL_Window* window) {
  auto pixels = kWindowIcon;
  static_assert(kWindowIcon.size() == kIconSize * kIconSize * 4);
  const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> icon(
      SDL_CreateSurfaceFrom(kIconSize, kIconSize, SDL_PIXELFORMAT_RGBA32,
                            pixels.data(), kIconSize * 4),
      SDL_DestroySurface);
  if (!icon || !SDL_SetWindowIcon(window, icon.get())) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Window icon unavailable: %s",
                SDL_GetError());
  }
}

float InitialWindowScale() {
  SDL_Rect work_area{};
  if (!SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &work_area)) {
    return kDefaultWindowScale;
  }
  return std::min(
      {kDefaultWindowScale,
       std::max(1, work_area.w - kWindowMargin) / float{kLayoutWidth},
       std::max(1, work_area.h - kWindowMargin) / float{kLayoutHeight}});
}

}  // namespace

bool GameView::Initialize() {
  const float scale = InitialWindowScale();
  const int width = std::max(1, static_cast<int>(kLayoutWidth * scale));
  const int height = std::max(1, static_cast<int>(kLayoutHeight * scale));
  decltype(window_) window(
      SDL_CreateWindow("Tetris", width, height,
                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_MAXIMIZED),
      SDL_DestroyWindow);
  if (!window) {
    return false;
  }
  SetWindowIcon(window.get());

  decltype(renderer_) renderer(SDL_CreateRenderer(window.get(), nullptr),
                               SDL_DestroyRenderer);
  if (!renderer ||
      !SDL_SetRenderLogicalPresentation(renderer.get(), kLayoutWidth,
                                        kLayoutHeight,
                                        SDL_LOGICAL_PRESENTATION_LETTERBOX) ||
      !SDL_SetRenderDrawBlendMode(renderer.get(), SDL_BLENDMODE_BLEND)) {
    return false;
  }

  window_.swap(window);
  renderer_.swap(renderer);
  return true;
}

bool GameView::Draw(const Game& game) const {
  auto* renderer = renderer_.get();
  SetColor(renderer, kBackground);
  if (!SDL_RenderClear(renderer)) {
    return false;
  }

  Fill(renderer, {kBoardX - 4, kBoardY - 4, kBoardWidth + 6, kBoardHeight + 6},
       kPanel);
  Fill(renderer, {kPanelX, kBoardY - 4, kPanelWidth, kBoardHeight + 6}, kPanel);

  for (int y = 0; y < Board::kHeight; ++y) {
    const bool clearing_row =
        game.clearing_lines() && game.board().IsRowFull(y);
    for (int x = 0; x < Board::kWidth; ++x) {
      const float cell_x = kBoardX + x * kCellSize;
      const float cell_y = kBoardY + y * kCellSize;
      DrawCell(renderer, cell_x, cell_y, game.board().At(x, y));
      if (clearing_row) {
        DrawClearEffect(renderer, x, cell_x, cell_y, game.clear_progress());
      }
    }
  }
  if (game.state() != Game::State::kOver && !game.clearing_lines()) {
    DrawPiece(renderer, game.active_piece(), kBoardX, kBoardY);
  }

  SetColor(renderer, kText);
  SDL_RenderDebugText(renderer, kBoardX, 18, "Tetris");
  SDL_RenderDebugText(renderer, kPanelTextX, 64, "NEXT");
  DrawPiece(renderer, Piece(game.next_kind()), kPanelX + 38, 91);

  SetColor(renderer, kMuted);
  SDL_RenderDebugText(renderer, kPanelTextX, 215, "SCORE");
  SDL_RenderDebugText(renderer, kPanelTextX, 266, "LINES");
  SDL_RenderDebugText(renderer, kPanelTextX, 317, "LEVEL");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY, "ARROWS  MOVE");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 20, "UP      ROTATE");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 40,
                      "DOWN    SOFT DROP");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 60,
                      "SPACE   HARD DROP");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 80, "P       PAUSE");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 100,
                      "R       RESTART");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 120, "ESC     QUIT");

  SetColor(renderer, kText);
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 234, "%lld",
                            static_cast<long long>(game.score()));
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 285, "%d", game.lines());
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 336, "%d", game.level());

  if (game.state() != Game::State::kPlaying) {
    Fill(renderer, {kBoardX, kOverlayY, kBoardWidth - 2, 78},
         {14, 19, 27, 240});
    SetColor(renderer, kText);
    if (game.state() == Game::State::kPaused) {
      SDL_RenderDebugText(renderer, kBoardCenterX - 24, kOverlayY + 19,
                          "PAUSED");
      SDL_RenderDebugText(renderer, kBoardCenterX - 52, kOverlayY + 41,
                          "P TO CONTINUE");
    } else {
      SDL_RenderDebugText(renderer, kBoardCenterX - 36, kOverlayY + 19,
                          "GAME OVER");
      SDL_RenderDebugText(renderer, kBoardCenterX - 48, kOverlayY + 41,
                          "R TO RESTART");
    }
  }

  return SDL_RenderPresent(renderer);
}

}  // namespace blockfall
