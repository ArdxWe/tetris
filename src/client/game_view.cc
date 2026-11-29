#include "game_view.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "board.h"
#include "game.h"
#include "piece.h"
#include "window_icon.h"

namespace tetris {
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
constexpr int kChatWidth = kLayoutWidth - 48;
constexpr int kChatHeight = 126;
constexpr int kChatRow = 18;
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

#ifdef _WIN32
SDL_Texture* CreateChatTexture(SDL_Renderer* renderer,
                               const std::vector<std::string>& lines) {
  const HDC dc = CreateCompatibleDC(nullptr);
  if (!dc) {
    return nullptr;
  }
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = kChatWidth;
  info.bmiHeader.biHeight = -kChatHeight;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  void* pixels = nullptr;
  const HBITMAP bitmap =
      CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
  const HFONT font =
      CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                  DEFAULT_PITCH, L"Microsoft YaHei UI");
  SDL_Texture* texture = nullptr;
  if (bitmap && font) {
    const auto previous_bitmap = SelectObject(dc, bitmap);
    const auto previous_font = SelectObject(dc, font);
    PatBlt(dc, 0, 0, kChatWidth, kChatHeight, BLACKNESS);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const auto& line = lines[i];
      const int size =
          MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(),
                              static_cast<int>(line.size()), nullptr, 0);
      if (size <= 0) {
        continue;
      }
      std::wstring wide(size, L'\0');
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(),
                          static_cast<int>(line.size()), wide.data(), size);
      const auto y = static_cast<LONG>(i * kChatRow);
      RECT row{0, y, kChatWidth, y + kChatRow};
      DrawTextW(dc, wide.data(), size, &row,
                DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | DT_VCENTER);
    }
    // Rasterize white text on black, then use its intensity as texture alpha.
    GdiFlush();
    auto* rgba = static_cast<Uint32*>(pixels);
    for (int i = 0; i < kChatWidth * kChatHeight; ++i) {
      rgba[i] = ((rgba[i] & 0xffu) << 24) | 0x00edf2fau;
    }
    texture =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                          SDL_TEXTUREACCESS_STATIC, kChatWidth, kChatHeight);
    if (texture &&
        (!SDL_UpdateTexture(texture, nullptr, pixels, kChatWidth * 4) ||
         !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND))) {
      SDL_DestroyTexture(texture);
      texture = nullptr;
    }
    SelectObject(dc, previous_font);
    SelectObject(dc, previous_bitmap);
  }
  if (font) DeleteObject(font);
  if (bitmap) DeleteObject(bitmap);
  DeleteDC(dc);
  return texture;
}
#endif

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

void GameView::SetTextInput(bool enabled) const {
  if (enabled) {
    SDL_StartTextInput(window_.get());
  } else {
    SDL_StopTextInput(window_.get());
  }
}

bool GameView::Draw(const Game& game, const std::string& online_status,
                    const std::string& opponent_board,
                    const std::string& input_prompt, bool online,
                    const std::vector<std::string>& chat,
                    const std::string& chat_prompt, bool can_chat) {
  auto* renderer = renderer_.get();
  const bool show_chat = can_chat || !chat.empty();
  if (chat_visible_ != show_chat) {
    chat_visible_ = show_chat;
    if (!SDL_SetRenderLogicalPresentation(
            renderer, kLayoutWidth,
            kLayoutHeight + (show_chat ? kChatHeight + 18 : 0),
            SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
      return false;
    }
  }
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
  if (opponent_board.empty()) {
    SDL_RenderDebugText(renderer, kPanelTextX, 391, "ARROWS  MOVE/ROTATE");
    SDL_RenderDebugText(renderer, kPanelTextX, 411, "SPACE   HARD DROP");
    SDL_RenderDebugText(renderer, kPanelTextX, 431, "P       PAUSE");
    SDL_RenderDebugText(renderer, kPanelTextX, 451, "R       RESTART");
    SDL_RenderDebugText(renderer, kPanelTextX, 471, "ESC     QUIT");
  } else {
    constexpr float cell = 6;
    SDL_RenderDebugText(renderer, kPanelTextX, 362, "OPPONENT");
    for (int y = 0; y < Board::kHeight; ++y) {
      for (int x = 0; x < Board::kWidth; ++x) {
        const auto kind = opponent_board[y * Board::kWidth + x] - '0';
        Fill(renderer,
             {kPanelTextX + x * cell, 377 + y * cell, cell - 1, cell - 1},
             kPieceColors[kind]);
      }
    }
  }
  SetColor(renderer, kMuted);
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 26,
                      "F2  CREATE ROOM");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 44, "F3  JOIN ROOM");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 62,
                      "F4  SERVER ADDRESS");
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 80, "F5  LEAVE ROOM");
  SetColor(renderer, kText);
  SDL_RenderDebugText(renderer, kPanelTextX, kControlsY + 108,
                      online_status.c_str());

  SetColor(renderer, kText);
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 234, "%lld",
                            static_cast<long long>(game.score()));
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 285, "%d", game.lines());
  SDL_RenderDebugTextFormat(renderer, kPanelTextX, 336, "%d", game.level());

  if (game.state() != Game::State::kPlaying && !online) {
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

  if (!input_prompt.empty()) {
    Fill(renderer, {kBoardX, kOverlayY, kBoardWidth - 2, 78},
         {14, 19, 27, 245});
    SetColor(renderer, kText);
    SDL_RenderDebugText(renderer, kBoardX + 10, kOverlayY + 18,
                        input_prompt.c_str());
    SDL_RenderDebugText(renderer, kBoardX + 10, kOverlayY + 43,
                        "ENTER  CONFIRM    ESC  CANCEL");
  }

  if (show_chat) {
    Fill(renderer,
         {kBoardX - 4, kLayoutHeight, kChatWidth + 8, kChatHeight + 8}, kPanel);
    auto lines = chat;
    lines.resize(kChatHeight / kChatRow - 1);
    lines.push_back(!chat_prompt.empty() ? "> " + chat_prompt
                    : can_chat           ? "F6  CHAT"
                                         : "");
#ifdef _WIN32
    // Re-rasterize text only when the history or draft changes.
    if (lines != chat_cache_) {
      chat_texture_.reset(CreateChatTexture(renderer, lines));
      chat_cache_ = lines;
    }
#endif
    const SDL_FRect area{kBoardX, kLayoutHeight + 4, kChatWidth, kChatHeight};
    if (chat_texture_) {
      SDL_RenderTexture(renderer, chat_texture_.get(), nullptr, &area);
    } else {
      SetColor(renderer, kText);
      for (std::size_t i = 0; i < lines.size(); ++i) {
        SDL_RenderDebugText(renderer, area.x, area.y + i * kChatRow,
                            lines[i].substr(0, kChatWidth / 8).c_str());
      }
    }
  }
  return SDL_RenderPresent(renderer);
}

}  // namespace tetris
