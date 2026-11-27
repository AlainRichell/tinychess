// Tiny Chess: a floating chess board. Fixed 132x132 window: a 2 px frame around the 8x8 board of
// 16 px cells. Win32 + GDI, no web engine inside; the window manners (Alt+drag, hotkey, pin, tray)
// follow Tiny Browser and Tiny Shell on purpose.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wincodec.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "tinychessversion.h"
#include "tinychessresources.h"

namespace {

// -------------------------------------------------------------------------------------------------
// Geometry and messages
// -------------------------------------------------------------------------------------------------

constexpr wchar_t kWindowClass[] = L"TinyChessWindow";
constexpr wchar_t kTitle[] = CHESS_PRODUCT_WIDE;
constexpr wchar_t kInstanceMutex[] = L"TinyChessInstance";
constexpr wchar_t kSettingsFile[] = L"tinychess.ini";
constexpr wchar_t kSettingsSection[] = L"options";

constexpr int kCell = 16;
constexpr int kSquares = 8;
constexpr int kBoard = kCell * kSquares;
constexpr int kBorder = 2;
constexpr int kWindowSize = kBoard + kBorder * 2;
constexpr int kMargin = 24;

constexpr UINT kTrayId = 1;
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kCommandShow = WM_APP + 2;
constexpr UINT kHotkeyToggle = 1;

constexpr int kMenuToggle = 100;
constexpr int kMenuNew = 101;
constexpr int kMenuPin = 102;
constexpr int kMenuSave = 103;
constexpr int kMenuExit = 104;

// -------------------------------------------------------------------------------------------------
// Palette and frame buffer
// -------------------------------------------------------------------------------------------------

constexpr uint32_t kColourBorder = 0xFF4A3423;
constexpr uint32_t kColourLight = 0xFFF0D9B5;
constexpr uint32_t kColourDark = 0xFFB58863;
constexpr uint32_t kColourLast = 0xFFFFE066;
constexpr uint32_t kColourSelect = 0xFFFFE066;
constexpr uint32_t kColourCheck = 0xFFD64535;
constexpr uint32_t kColourDot = 0xFF3C5A3C;
constexpr uint32_t kColourMate = 0xFFB03A2E;
constexpr uint32_t kColourDraw = 0xFF6E6E6E;

uint32_t g_frame[kWindowSize * kWindowSize];

uint32_t Blend(uint32_t dst, uint32_t src, int alpha) {
  const int weight = std::clamp(alpha, 0, 255);
  const int inverse = 255 - weight;
  const int r = (((src >> 16) & 0xFF) * weight + ((dst >> 16) & 0xFF) * inverse) / 255;
  const int g = (((src >> 8) & 0xFF) * weight + ((dst >> 8) & 0xFF) * inverse) / 255;
  const int b = ((src & 0xFF) * weight + (dst & 0xFF) * inverse) / 255;
  return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

void Pixel(int x, int y, uint32_t colour) {
  if (x < 0 || y < 0 || x >= kWindowSize || y >= kWindowSize) return;
  g_frame[y * kWindowSize + x] = colour;
}

void BlendPixel(int x, int y, uint32_t colour, int alpha) {
  if (x < 0 || y < 0 || x >= kWindowSize || y >= kWindowSize) return;
  g_frame[y * kWindowSize + x] = Blend(g_frame[y * kWindowSize + x], colour, alpha);
}

void Fill(int x, int y, int width, int height, uint32_t colour) {
  for (int row = y; row < y + height; ++row) {
    for (int column = x; column < x + width; ++column) Pixel(column, row, colour);
  }
}

void BlendRect(int x, int y, int width, int height, uint32_t colour, int alpha) {
  for (int row = y; row < y + height; ++row) {
    for (int column = x; column < x + width; ++column) BlendPixel(column, row, colour, alpha);
  }
}

// -------------------------------------------------------------------------------------------------
// Piece art
// -------------------------------------------------------------------------------------------------

// The twelve sprites are 16x16 PNGs under assets/pieces, embedded as RCDATA by tinychess.rc and
// decoded into g_art at startup. Editing a PNG and rebuilding is the whole workflow.

// -------------------------------------------------------------------------------------------------
// Chess rules
// -------------------------------------------------------------------------------------------------

enum PieceType : int8_t {
  kEmpty = 0,
  kPawn = 1,
  kKnight = 2,
  kBishop = 3,
  kRook = 4,
  kQueen = 5,
  kKing = 6
};

constexpr uint8_t kCastleWhiteKing = 1;
constexpr uint8_t kCastleWhiteQueen = 2;
constexpr uint8_t kCastleBlackKing = 4;
constexpr uint8_t kCastleBlackQueen = 8;

struct Position {
  int8_t board[64];
  bool blackToMove;
  int ep;
  uint8_t castle;
};

struct Move {
  uint8_t from;
  uint8_t to;
  uint8_t promo;
  bool castle;
  bool ep;
};

bool IsBlack(int piece) { return piece < 0; }

int TypeOf(int piece) { return piece < 0 ? -piece : piece; }

int Square(int row, int column) { return row * 8 + column; }

bool Attacked(const Position& position, int square, bool byBlack) {
  if (square < 0) return false;
  const int row = square / 8;
  const int column = square % 8;

  const int8_t enemyPawn = byBlack ? -kPawn : kPawn;
  const int pawnRow = byBlack ? row - 1 : row + 1;
  if (pawnRow >= 0 && pawnRow < 8) {
    if (column > 0 && position.board[Square(pawnRow, column - 1)] == enemyPawn) return true;
    if (column < 7 && position.board[Square(pawnRow, column + 1)] == enemyPawn) return true;
  }

  const int8_t enemyKnight = byBlack ? -kKnight : kKnight;
  constexpr int knightSteps[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
                                     {1, -2},  {1, 2},  {2, -1},  {2, 1}};
  for (const auto& step : knightSteps) {
    const int r = row + step[0];
    const int c = column + step[1];
    if (r >= 0 && r < 8 && c >= 0 && c < 8 && position.board[Square(r, c)] == enemyKnight) {
      return true;
    }
  }

  const int8_t enemyKing = byBlack ? -kKing : kKing;
  for (int dr = -1; dr <= 1; ++dr) {
    for (int dc = -1; dc <= 1; ++dc) {
      if (!dr && !dc) continue;
      const int r = row + dr;
      const int c = column + dc;
      if (r >= 0 && r < 8 && c >= 0 && c < 8 && position.board[Square(r, c)] == enemyKing) {
        return true;
      }
    }
  }

  const int8_t enemyRook = byBlack ? -kRook : kRook;
  const int8_t enemyBishop = byBlack ? -kBishop : kBishop;
  const int8_t enemyQueen = byBlack ? -kQueen : kQueen;
  constexpr int rookSteps[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  constexpr int bishopSteps[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};

  for (const auto& step : rookSteps) {
    int r = row + step[0];
    int c = column + step[1];
    while (r >= 0 && r < 8 && c >= 0 && c < 8) {
      const int piece = position.board[Square(r, c)];
      if (piece) {
        if (piece == enemyRook || piece == enemyQueen) return true;
        break;
      }
      r += step[0];
      c += step[1];
    }
  }
  for (const auto& step : bishopSteps) {
    int r = row + step[0];
    int c = column + step[1];
    while (r >= 0 && r < 8 && c >= 0 && c < 8) {
      const int piece = position.board[Square(r, c)];
      if (piece) {
        if (piece == enemyBishop || piece == enemyQueen) return true;
        break;
      }
      r += step[0];
      c += step[1];
    }
  }
  return false;
}

int KingSquare(const Position& position, bool black) {
  const int8_t king = black ? -kKing : kKing;
  for (int square = 0; square < 64; ++square) {
    if (position.board[square] == king) return square;
  }
  return -1;
}

void AddMove(std::vector<Move>& moves, int from, int to, int promo = 0, bool castle = false,
             bool ep = false) {
  Move move{};
  move.from = (uint8_t)from;
  move.to = (uint8_t)to;
  move.promo = (uint8_t)promo;
  move.castle = castle;
  move.ep = ep;
  moves.push_back(move);
}

void GeneratePseudo(const Position& position, std::vector<Move>& moves) {
  const bool black = position.blackToMove;
  constexpr int knightSteps[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
                                     {1, -2},  {1, 2},  {2, -1},  {2, 1}};
  constexpr int kingSteps[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
                                   {0, 1},   {1, -1}, {1, 0},  {1, 1}};
  constexpr int rookSteps[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
  constexpr int bishopSteps[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
  const int promoPieces[4] = {kKnight, kBishop, kRook, kQueen};

  for (int square = 0; square < 64; ++square) {
    const int piece = position.board[square];
    if (!piece || IsBlack(piece) != black) continue;
    const int type = TypeOf(piece);
    const int row = square / 8;
    const int column = square % 8;

    if (type == kPawn) {
      const int direction = black ? 1 : -1;
      const int startRow = black ? 1 : 6;
      const int promotionRow = black ? 7 : 0;
      const int oneRow = row + direction;
      if (oneRow >= 0 && oneRow < 8) {
        const int oneSquare = Square(oneRow, column);
        if (!position.board[oneSquare]) {
          if (oneRow == promotionRow) {
            for (int promo : promoPieces) AddMove(moves, square, oneSquare, promo);
          } else {
            AddMove(moves, square, oneSquare);
            const int twoRow = row + direction * 2;
            if (row == startRow && !position.board[Square(twoRow, column)]) {
              AddMove(moves, square, Square(twoRow, column));
            }
          }
        }
        for (int dc : {-1, 1}) {
          const int targetColumn = column + dc;
          if (targetColumn < 0 || targetColumn > 7) continue;
          const int targetSquare = Square(oneRow, targetColumn);
          const int target = position.board[targetSquare];
          if (target && IsBlack(target) != black) {
            if (oneRow == promotionRow) {
              for (int promo : promoPieces) AddMove(moves, square, targetSquare, promo);
            } else {
              AddMove(moves, square, targetSquare);
            }
          } else if (targetSquare == position.ep) {
            AddMove(moves, square, targetSquare, 0, false, true);
          }
        }
      }
      continue;
    }

    if (type == kKnight) {
      for (const auto& step : knightSteps) {
        const int r = row + step[0];
        const int c = column + step[1];
        if (r < 0 || r > 7 || c < 0 || c > 7) continue;
        const int target = position.board[Square(r, c)];
        if (!target || IsBlack(target) != black) AddMove(moves, square, Square(r, c));
      }
      continue;
    }

    if (type == kKing) {
      for (const auto& step : kingSteps) {
        const int r = row + step[0];
        const int c = column + step[1];
        if (r < 0 || r > 7 || c < 0 || c > 7) continue;
        const int target = position.board[Square(r, c)];
        if (!target || IsBlack(target) != black) AddMove(moves, square, Square(r, c));
      }
      continue;
    }

    const bool slants = type == kBishop || type == kQueen;
    const bool straights = type == kRook || type == kQueen;
    for (int pass = 0; pass < 2; ++pass) {
      if (pass == 0 && !straights) continue;
      if (pass == 1 && !slants) continue;
      const auto& steps = pass == 0 ? rookSteps : bishopSteps;
      for (const auto& step : steps) {
        int r = row + step[0];
        int c = column + step[1];
        while (r >= 0 && r < 8 && c >= 0 && c < 8) {
          const int target = position.board[Square(r, c)];
          if (!target) {
            AddMove(moves, square, Square(r, c));
          } else {
            if (IsBlack(target) != black) AddMove(moves, square, Square(r, c));
            break;
          }
          r += step[0];
          c += step[1];
        }
      }
    }
  }

  const int kingSquare = black ? 4 : 60;
  if (KingSquare(position, black) != kingSquare) return;
  if (Attacked(position, kingSquare, !black)) return;

  if (black) {
    if ((position.castle & kCastleBlackKing) && position.board[7] == -kRook &&
        !position.board[5] && !position.board[6] &&
        !Attacked(position, 5, false) && !Attacked(position, 6, false)) {
      AddMove(moves, kingSquare, 6, 0, true);
    }
    if ((position.castle & kCastleBlackQueen) && position.board[0] == -kRook &&
        !position.board[1] && !position.board[2] && !position.board[3] &&
        !Attacked(position, 3, false) && !Attacked(position, 2, false)) {
      AddMove(moves, kingSquare, 2, 0, true);
    }
  } else {
    if ((position.castle & kCastleWhiteKing) && position.board[63] == kRook &&
        !position.board[61] && !position.board[62] &&
        !Attacked(position, 61, true) && !Attacked(position, 62, true)) {
      AddMove(moves, kingSquare, 62, 0, true);
    }
    if ((position.castle & kCastleWhiteQueen) && position.board[56] == kRook &&
        !position.board[57] && !position.board[58] && !position.board[59] &&
        !Attacked(position, 59, true) && !Attacked(position, 58, true)) {
      AddMove(moves, kingSquare, 58, 0, true);
    }
  }
}

void ApplyMove(Position& position, const Move& move) {
  const bool moverBlack = position.blackToMove;
  const int piece = position.board[move.from];
  const int type = TypeOf(piece);

  if (move.ep) {
    const int capturedRow = move.to / 8 + (moverBlack ? -1 : 1);
    position.board[Square(capturedRow, move.to % 8)] = kEmpty;
  }

  position.board[move.from] = kEmpty;
  position.board[move.to] =
      (int8_t)(move.promo ? (moverBlack ? -move.promo : move.promo) : piece);

  if (move.castle) {
    if (move.to == 62) {
      position.board[61] = position.board[63];
      position.board[63] = kEmpty;
    } else if (move.to == 58) {
      position.board[59] = position.board[56];
      position.board[56] = kEmpty;
    } else if (move.to == 6) {
      position.board[5] = position.board[7];
      position.board[7] = kEmpty;
    } else if (move.to == 2) {
      position.board[3] = position.board[0];
      position.board[0] = kEmpty;
    }
  }

  position.ep = -1;
  if (type == kPawn && (move.to - move.from == 16 || move.from - move.to == 16)) {
    position.ep = (move.from + move.to) / 2;
  }

  if (type == kKing) {
    position.castle &= moverBlack ? (uint8_t)~(kCastleBlackKing | kCastleBlackQueen)
                                  : (uint8_t)~(kCastleWhiteKing | kCastleWhiteQueen);
  }
  // A rook that leaves or is captured on its home square loses that side's castling right.
  if (move.from == 63 || move.to == 63) position.castle &= (uint8_t)~kCastleWhiteKing;
  if (move.from == 56 || move.to == 56) position.castle &= (uint8_t)~kCastleWhiteQueen;
  if (move.from == 7 || move.to == 7) position.castle &= (uint8_t)~kCastleBlackKing;
  if (move.from == 0 || move.to == 0) position.castle &= (uint8_t)~kCastleBlackQueen;

  position.blackToMove = !position.blackToMove;
}

std::vector<Move> LegalMoves(const Position& position) {
  std::vector<Move> pseudo;
  GeneratePseudo(position, pseudo);
  std::vector<Move> legal;
  const bool moverBlack = position.blackToMove;
  for (const Move& move : pseudo) {
    Position after = position;
    ApplyMove(after, move);
    const int king = KingSquare(after, moverBlack);
    if (!Attacked(after, king, !moverBlack)) legal.push_back(move);
  }
  return legal;
}

int PieceFromLetter(char letter) {
  switch (letter) {
    case 'p':
      return kPawn;
    case 'n':
      return kKnight;
    case 'b':
      return kBishop;
    case 'r':
      return kRook;
    case 'q':
      return kQueen;
    case 'k':
      return kKing;
    default:
      return kEmpty;
  }
}

Position InitialPosition() {
  Position position{};
  std::memset(position.board, 0, sizeof(position.board));
  const char* back = "rnbqkbnr";
  for (int column = 0; column < 8; ++column) {
    position.board[Square(0, column)] = (int8_t)-PieceFromLetter(back[column]);
    position.board[Square(1, column)] = -kPawn;
    position.board[Square(6, column)] = kPawn;
    position.board[Square(7, column)] = (int8_t)PieceFromLetter(back[column]);
  }
  position.blackToMove = false;
  position.ep = -1;
  position.castle = kCastleWhiteKing | kCastleWhiteQueen | kCastleBlackKing | kCastleBlackQueen;
  return position;
}

// -------------------------------------------------------------------------------------------------
// Game state
// -------------------------------------------------------------------------------------------------

enum class GameState { Playing, Checkmate, Stalemate };

Position g_position = InitialPosition();
std::vector<Move> g_legal;
std::vector<Move> g_selectedMoves;
int g_selected = -1;
int g_lastFrom = -1;
int g_lastTo = -1;
int g_checkSquare = -1;
bool g_inCheck = false;
GameState g_state = GameState::Playing;

bool g_pinned = true;
bool g_hasSavedPosition = false;
int g_savedX = 0;
int g_savedY = 0;

HWND g_window = nullptr;
HINSTANCE g_instance = nullptr;
std::wstring g_settingsPath;

IWICImagingFactory* g_wic = nullptr;
uint32_t g_art[2][6][kCell * kCell] = {};

NOTIFYICONDATAW g_tray{};
HICON g_trayIcon = nullptr;
HICON g_iconSmall = nullptr;
HICON g_iconBig = nullptr;
bool g_trayAdded = false;

// -------------------------------------------------------------------------------------------------
// Settings
// -------------------------------------------------------------------------------------------------

std::wstring ReadSetting(const wchar_t* key, const wchar_t* fallback) {
  wchar_t value[256] = {};
  GetPrivateProfileStringW(kSettingsSection, key, fallback, value, 256, g_settingsPath.c_str());
  return value;
}

int ReadSettingInt(const wchar_t* key, int fallback) {
  return GetPrivateProfileIntW(kSettingsSection, key, fallback, g_settingsPath.c_str());
}

void WriteSettingInt(const wchar_t* key, int value) {
  wchar_t text[24] = {};
  wsprintfW(text, L"%d", value);
  WritePrivateProfileStringW(kSettingsSection, key, text, g_settingsPath.c_str());
}

void LoadOptions() {
  g_pinned = ReadSettingInt(L"Pinned", 1) != 0;

  const std::wstring x = ReadSetting(L"WindowX", L"");
  const std::wstring y = ReadSetting(L"WindowY", L"");
  if (!x.empty() && !y.empty()) {
    g_savedX = (int)wcstol(x.c_str(), nullptr, 10);
    g_savedY = (int)wcstol(y.c_str(), nullptr, 10);
    g_hasSavedPosition = true;
  }
}

void SaveOptions() {
  WriteSettingInt(L"Pinned", g_pinned ? 1 : 0);
}

void SavePosition() {
  if (!g_window) return;
  RECT rect{};
  GetWindowRect(g_window, &rect);
  WriteSettingInt(L"WindowX", rect.left);
  WriteSettingInt(L"WindowY", rect.top);
}

// -------------------------------------------------------------------------------------------------
// Piece art loading
// -------------------------------------------------------------------------------------------------

bool LoadPiecePng(int resourceId, uint32_t* pixels) {
  HRSRC resource = FindResourceW(g_instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
  if (!resource) return false;
  const DWORD size = SizeofResource(g_instance, resource);
  HGLOBAL handle = LoadResource(g_instance, resource);
  void* data = handle ? LockResource(handle) : nullptr;
  if (!data || !size) return false;

  IWICStream* stream = nullptr;
  IWICBitmapDecoder* decoder = nullptr;
  IWICBitmapFrameDecode* frame = nullptr;
  IWICFormatConverter* converter = nullptr;
  bool loaded = false;

  if (SUCCEEDED(g_wic->CreateStream(&stream)) &&
      SUCCEEDED(stream->InitializeFromMemory((BYTE*)data, size)) &&
      SUCCEEDED(g_wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad,
                                               &decoder)) &&
      SUCCEEDED(decoder->GetFrame(0, &frame))) {
    UINT width = 0;
    UINT height = 0;
    if (SUCCEEDED(frame->GetSize(&width, &height)) && width == kCell && height == kCell &&
        SUCCEEDED(g_wic->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA,
                                        WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom))) {
      loaded = SUCCEEDED(converter->CopyPixels(nullptr, kCell * 4, kCell * kCell * 4,
                                               (BYTE*)pixels));
    }
  }

  if (converter) converter->Release();
  if (frame) frame->Release();
  if (decoder) decoder->Release();
  if (stream) stream->Release();
  return loaded;
}

bool LoadArt() {
  if (!g_wic &&
      FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&g_wic)))) {
    return false;
  }
  static const int ids[2][6] = {
      {IDR_PIECE_W_PAWN, IDR_PIECE_W_KNIGHT, IDR_PIECE_W_BISHOP, IDR_PIECE_W_ROOK,
       IDR_PIECE_W_QUEEN, IDR_PIECE_W_KING},
      {IDR_PIECE_B_PAWN, IDR_PIECE_B_KNIGHT, IDR_PIECE_B_BISHOP, IDR_PIECE_B_ROOK,
       IDR_PIECE_B_QUEEN, IDR_PIECE_B_KING}};
  for (int side = 0; side < 2; ++side) {
    for (int type = 0; type < 6; ++type) {
      if (!LoadPiecePng(ids[side][type], g_art[side][type])) return false;
    }
  }
  return true;
}

// -------------------------------------------------------------------------------------------------
// Painting
// -------------------------------------------------------------------------------------------------

void DrawSquareTint(int square, uint32_t colour, int alpha) {
  const int x = kBorder + (square % 8) * kCell;
  const int y = kBorder + (square / 8) * kCell;
  BlendRect(x, y, kCell, kCell, colour, alpha);
}

void DrawSquareRing(int square, uint32_t colour, int alpha) {
  const int x = kBorder + (square % 8) * kCell;
  const int y = kBorder + (square / 8) * kCell;
  BlendRect(x, y, kCell, 1, colour, alpha);
  BlendRect(x, y + kCell - 1, kCell, 1, colour, alpha);
  BlendRect(x, y, 1, kCell, colour, alpha);
  BlendRect(x + kCell - 1, y, 1, kCell, colour, alpha);
}

void DrawTargetDot(int square, uint32_t colour, int alpha, bool capture) {
  const int x = kBorder + (square % 8) * kCell;
  const int y = kBorder + (square / 8) * kCell;
  if (capture) {
    for (int i = 3; i <= 12; ++i) {
      BlendPixel(x + i, y + 3, colour, alpha);
      BlendPixel(x + i, y + 12, colour, alpha);
      BlendPixel(x + 3, y + i, colour, alpha);
      BlendPixel(x + 12, y + i, colour, alpha);
    }
  } else {
    BlendRect(x + 6, y + 6, 4, 4, colour, alpha);
  }
}

void DrawPiece(int square, int piece) {
  const bool black = IsBlack(piece);
  const int type = TypeOf(piece);
  if (type < kPawn || type > kKing) return;
  const uint32_t* art = g_art[black ? 1 : 0][type - 1];
  const int x = kBorder + (square % 8) * kCell;
  const int y = kBorder + (square / 8) * kCell;
  for (int row = 0; row < 16; ++row) {
    for (int column = 0; column < 16; ++column) {
      const uint32_t colour = art[row * 16 + column];
      const int alpha = (int)(colour >> 24);
      if (alpha == 255) {
        Pixel(x + column, y + row, colour);
      } else if (alpha > 0) {
        BlendPixel(x + column, y + row, colour, alpha);
      }
    }
  }
}

void PaintBoard() {
  const uint32_t border = g_state == GameState::Checkmate
                              ? kColourMate
                              : (g_state == GameState::Stalemate ? kColourDraw : kColourBorder);
  Fill(0, 0, kWindowSize, kWindowSize, border);

  for (int row = 0; row < 8; ++row) {
    for (int column = 0; column < 8; ++column) {
      Fill(kBorder + column * kCell, kBorder + row * kCell, kCell, kCell,
           (row + column) % 2 == 0 ? kColourLight : kColourDark);
    }
  }

  if (g_lastFrom >= 0) DrawSquareTint(g_lastFrom, kColourLast, 55);
  if (g_lastTo >= 0) DrawSquareTint(g_lastTo, kColourLast, 55);
  if (g_inCheck && g_checkSquare >= 0) DrawSquareTint(g_checkSquare, kColourCheck, 80);
  if (g_selected >= 0) DrawSquareTint(g_selected, kColourSelect, 65);

  for (int square = 0; square < 64; ++square) {
    const int piece = g_position.board[square];
    if (piece) DrawPiece(square, piece);
  }

  if (g_selected >= 0) DrawSquareRing(g_selected, kColourSelect, 255);

  bool drawn[64] = {};
  for (const Move& move : g_selectedMoves) {
    if (drawn[move.to]) continue;
    drawn[move.to] = true;
    const bool capture = g_position.board[move.to] != 0 || move.ep;
    DrawTargetDot(move.to, kColourDot, capture ? 190 : 210, capture);
  }
}

void Present(HWND window) {
  PaintBoard();
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = kWindowSize;
  info.bmiHeader.biHeight = -kWindowSize;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  HDC dc = GetDC(window);
  if (!dc) return;
  StretchDIBits(dc, 0, 0, kWindowSize, kWindowSize, 0, 0, kWindowSize, kWindowSize, g_frame, &info,
                DIB_RGB_COLORS, SRCCOPY);
  ReleaseDC(window, dc);
}

// -------------------------------------------------------------------------------------------------
// Game flow
// -------------------------------------------------------------------------------------------------

std::wstring StatusLine() {
  if (g_state == GameState::Checkmate) return L"Tiny Chess — jaque mate";
  if (g_state == GameState::Stalemate) return L"Tiny Chess — tablas por ahogado";
  std::wstring text = L"Tiny Chess — juegan ";
  text += g_position.blackToMove ? L"negras" : L"blancas";
  if (g_inCheck) text += L" (jaque)";
  return text;
}

void UpdateTrayTip() {
  if (!g_trayAdded) return;
  const std::wstring text = StatusLine();
  StringCchCopyW(g_tray.szTip, ARRAYSIZE(g_tray.szTip), text.c_str());
  Shell_NotifyIconW(NIM_MODIFY, &g_tray);
}

void RefreshPosition() {
  g_inCheck = Attacked(g_position, KingSquare(g_position, g_position.blackToMove),
                       !g_position.blackToMove);
  g_checkSquare = g_inCheck ? KingSquare(g_position, g_position.blackToMove) : -1;
  g_legal = LegalMoves(g_position);
  if (g_legal.empty()) {
    g_state = g_inCheck ? GameState::Checkmate : GameState::Stalemate;
  } else {
    g_state = GameState::Playing;
  }
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void ResetGame() {
  g_position = InitialPosition();
  g_selected = -1;
  g_selectedMoves.clear();
  g_lastFrom = -1;
  g_lastTo = -1;
  RefreshPosition();
}

void PlayMove(const Move& move) {
  ApplyMove(g_position, move);
  g_lastFrom = move.from;
  g_lastTo = move.to;
  g_selected = -1;
  g_selectedMoves.clear();
  RefreshPosition();
}

void BoardClick(int row, int column) {
  if (g_state != GameState::Playing) return;
  const int square = Square(row, column);
  const int piece = g_position.board[square];

  if (g_selected >= 0) {
    const Move* chosen = nullptr;
    for (const Move& move : g_selectedMoves) {
      if (move.to != square) continue;
      if (!chosen || move.promo == kQueen) chosen = &move;
    }
    if (chosen) {
      PlayMove(*chosen);
      return;
    }
  }

  if (piece && IsBlack(piece) == g_position.blackToMove) {
    g_selected = square;
    g_selectedMoves.clear();
    for (const Move& move : g_legal) {
      if (move.from == square) g_selectedMoves.push_back(move);
    }
  } else {
    g_selected = -1;
    g_selectedMoves.clear();
  }
  InvalidateRect(g_window, nullptr, FALSE);
}

// -------------------------------------------------------------------------------------------------
// Window behaviour
// -------------------------------------------------------------------------------------------------

void ApplyPinned() {
  if (!g_window) return;
  const LONG_PTR style = GetWindowLongPtrW(g_window, GWL_EXSTYLE);
  const LONG_PTR wanted = (style & ~(WS_EX_APPWINDOW | WS_EX_TOOLWINDOW)) |
                          (g_pinned ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW);
  if (wanted != style) {
    const bool visible = IsWindowVisible(g_window) != FALSE;
    SetWindowLongPtrW(g_window, GWL_EXSTYLE, wanted);
    if (visible) {
      ShowWindow(g_window, SW_HIDE);
      ShowWindow(g_window, SW_SHOW);
    }
  }
  SetWindowPos(g_window, g_pinned ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void ShowChessWindow() {
  if (!g_window) return;
  ShowWindow(g_window, SW_SHOW);
  ApplyPinned();
  SetForegroundWindow(g_window);
  SetFocus(g_window);
  Present(g_window);
}

void ToggleChessWindow() {
  if (!g_window) return;
  if (IsWindowVisible(g_window)) {
    ShowWindow(g_window, SW_HIDE);
  } else {
    ShowChessWindow();
  }
}

HICON MakeIcon(int size) {
  HDC dc = CreateCompatibleDC(nullptr);
  if (!dc) return LoadIconW(nullptr, IDI_APPLICATION);

  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = size;
  info.bmiHeader.biHeight = -size;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;

  void* bits = nullptr;
  HBITMAP colour = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!colour || !bits) {
    DeleteDC(dc);
    return LoadIconW(nullptr, IDI_APPLICATION);
  }
  BYTE* pixels = (BYTE*)bits;
  std::memset(pixels, 0, (size_t)size * size * 4);

  const int scale = std::max(1, size / 16);
  const int offset = (size - 16 * scale) / 2;
  const uint32_t* art = g_art[0][kKnight - 1];
  for (int row = 0; row < 16; ++row) {
    for (int column = 0; column < 16; ++column) {
      const uint32_t colourValue = art[row * 16 + column];
      const int alpha = (int)(colourValue >> 24);
      if (!alpha) continue;
      for (int dy = 0; dy < scale; ++dy) {
        for (int dx = 0; dx < scale; ++dx) {
          const int x = offset + column * scale + dx;
          const int y = offset + row * scale + dy;
          if (x < 0 || y < 0 || x >= size || y >= size) continue;
          BYTE* pixel = pixels + ((size_t)y * size + x) * 4;
          pixel[0] = (BYTE)(colourValue & 0xFF);
          pixel[1] = (BYTE)((colourValue >> 8) & 0xFF);
          pixel[2] = (BYTE)((colourValue >> 16) & 0xFF);
          pixel[3] = (BYTE)alpha;
        }
      }
    }
  }

  std::vector<BYTE> maskBits((size_t)(((size + 15) / 16) * 2) * (size_t)size, 0);
  HBITMAP mask = CreateBitmap(size, size, 1, 1, maskBits.data());
  ICONINFO icon{TRUE, 0, 0, mask, colour};
  HICON result = CreateIconIndirect(&icon);
  DeleteObject(mask);
  DeleteObject(colour);
  DeleteDC(dc);
  return result ? result : LoadIconW(nullptr, IDI_APPLICATION);
}

void AddTrayIcon() {
  if (!g_window) return;
  g_trayIcon = MakeIcon(32);
  g_tray = {};
  g_tray.cbSize = sizeof(g_tray);
  g_tray.hWnd = g_window;
  g_tray.uID = kTrayId;
  g_tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  g_tray.uCallbackMessage = kTrayMessage;
  g_tray.hIcon = g_trayIcon;
  StringCchCopyW(g_tray.szTip, ARRAYSIZE(g_tray.szTip), CHESS_PRODUCT_WIDE);
  g_trayAdded = Shell_NotifyIconW(NIM_ADD, &g_tray) != FALSE;
  UpdateTrayTip();
}

void RemoveTrayIcon() {
  if (!g_window || !g_trayAdded) return;
  Shell_NotifyIconW(NIM_DELETE, &g_tray);
  g_trayAdded = false;
  if (g_trayIcon) {
    DestroyIcon(g_trayIcon);
    g_trayIcon = nullptr;
  }
}

void ShowTrayMenu() {
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  const bool visible = IsWindowVisible(g_window) != FALSE;
  AppendMenuW(menu, MF_STRING, kMenuToggle, visible ? L"Ocultar" : L"Mostrar");
  AppendMenuW(menu, MF_STRING, kMenuNew, L"Nueva partida");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING | (g_pinned ? MF_CHECKED : 0), kMenuPin, L"Siempre encima");
  AppendMenuW(menu, MF_STRING, kMenuSave, L"Guardar posición");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kMenuExit, L"Salir");

  POINT point{};
  GetCursorPos(&point);
  SetForegroundWindow(g_window);
  TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, point.x, point.y, 0, g_window, nullptr);
  DestroyMenu(menu);
}

// -------------------------------------------------------------------------------------------------
// Window procedure
// -------------------------------------------------------------------------------------------------

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_NCCALCSIZE:
      if (wparam) return 0;
      break;

    case WM_ERASEBKGND:
      return 1;

    case WM_PAINT: {
      PAINTSTRUCT paint{};
      BeginPaint(window, &paint);
      EndPaint(window, &paint);
      Present(window);
      return 0;
    }

    case WM_NCHITTEST: {
      POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
      ScreenToClient(window, &point);
      if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) return HTCAPTION;
      RECT client{};
      GetClientRect(window, &client);
      if (point.x < kBorder || point.y < kBorder || point.x >= client.right - kBorder ||
          point.y >= client.bottom - kBorder) {
        return HTCAPTION;
      }
      return HTCLIENT;
    }

    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        SetCursor(LoadCursorW(nullptr, alt ? IDC_SIZEALL : IDC_ARROW));
        return TRUE;
      }
      break;

    case WM_LBUTTONDOWN: {
      const int x = GET_X_LPARAM(lparam);
      const int y = GET_Y_LPARAM(lparam);
      if (x >= kBorder && y >= kBorder && x < kBorder + kBoard && y < kBorder + kBoard) {
        BoardClick((y - kBorder) / kCell, (x - kBorder) / kCell);
      }
      return 0;
    }

    case WM_RBUTTONUP:
      ShowTrayMenu();
      return 0;

    case WM_SYSKEYDOWN:
      if (wparam == VK_MENU) return 0;
      break;

    case WM_SYSKEYUP:
      if (wparam == VK_MENU) return 0;
      break;

    case WM_SYSCHAR:
      return 0;

    case WM_HOTKEY:
      if (wparam == kHotkeyToggle) ToggleChessWindow();
      return 0;

    case WM_DPICHANGED: {
      const RECT* suggested = (const RECT*)lparam;
      SetWindowPos(window, nullptr, suggested->left, suggested->top, kWindowSize, kWindowSize,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      Present(window);
      return 0;
    }

    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case kMenuToggle:
          ToggleChessWindow();
          return 0;
        case kMenuNew:
          ResetGame();
          return 0;
        case kMenuPin:
          g_pinned = !g_pinned;
          SaveOptions();
          ApplyPinned();
          return 0;
        case kMenuSave:
          SavePosition();
          return 0;
        case kMenuExit:
          DestroyWindow(window);
          return 0;
        default:
          break;
      }
      break;

    case kCommandShow:
      ShowChessWindow();
      return 0;

    case kTrayMessage: {
      const UINT event = (UINT)LOWORD(lparam);
      if (event == WM_LBUTTONUP) {
        ToggleChessWindow();
      } else if (event == WM_RBUTTONUP) {
        ShowTrayMenu();
      }
      return 0;
    }

    case WM_CLOSE:
      ShowWindow(window, SW_HIDE);
      return 0;

    case WM_DESTROY:
      SaveOptions();
      RemoveTrayIcon();
      UnregisterHotKey(window, kHotkeyToggle);
      PostQuitMessage(0);
      return 0;

    default:
      break;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  g_instance = instance;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

  HANDLE single = CreateMutexW(nullptr, FALSE, kInstanceMutex);
  if (single && GetLastError() == ERROR_ALREADY_EXISTS) {
    if (HWND running = FindWindowW(kWindowClass, nullptr)) {
      PostMessageW(running, kCommandShow, 0, 0);
    }
    return 0;
  }

  wchar_t settings[MAX_PATH] = {};
  GetModuleFileNameW(instance, settings, MAX_PATH);
  PathRemoveFileSpecW(settings);
  PathAppendW(settings, kSettingsFile);
  g_settingsPath = settings;

  LoadOptions();

  if (!LoadArt()) {
    MessageBoxW(nullptr,
                L"No pude leer las piezas incrustadas. Revisá que los 12 PNG de assets\\pieces "
                L"midan 16×16 y tengan fondo transparente.",
                CHESS_PRODUCT_WIDE, MB_ICONERROR);
    return 1;
  }

  WNDCLASSEXW windowClass{};
  windowClass.cbSize = sizeof(windowClass);
  windowClass.style = CS_HREDRAW | CS_VREDRAW;
  windowClass.lpfnWndProc = WindowProc;
  windowClass.hInstance = instance;
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&windowClass)) return 1;

  RECT work{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  int x = work.right - kWindowSize - kMargin;
  int y = work.bottom - kWindowSize - kMargin;
  if (g_hasSavedPosition) {
    x = g_savedX;
    y = g_savedY;
  }
  RECT place{x, y, x + kWindowSize, y + kWindowSize};
  if (!MonitorFromRect(&place, MONITOR_DEFAULTTONULL)) {
    x = work.right - kWindowSize - kMargin;
    y = work.bottom - kWindowSize - kMargin;
  }

  const LONG exStyle = g_pinned ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW;
  g_window = CreateWindowExW(exStyle, kWindowClass, kTitle, WS_POPUP, x, y, kWindowSize,
                             kWindowSize, nullptr, nullptr, instance, nullptr);
  if (!g_window) return 1;

  SetWindowPos(g_window, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

  g_iconSmall = MakeIcon(16);
  g_iconBig = MakeIcon(32);
  SendMessageW(g_window, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
  SendMessageW(g_window, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);

  ShowWindow(g_window, SW_SHOW);
  ApplyPinned();
  Present(g_window);
  RegisterHotKey(g_window, kHotkeyToggle, MOD_CONTROL | MOD_ALT, 'C');
  AddTrayIcon();
  RefreshPosition();

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  if (g_iconSmall) DestroyIcon(g_iconSmall);
  if (g_iconBig) DestroyIcon(g_iconBig);
  if (g_wic) g_wic->Release();
  CoUninitialize();
  return 0;
}
