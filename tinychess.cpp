// Tiny Chess: a floating chess board. Fixed 132x132 window: a 2 px frame around the 8x8 board of
// 16 px cells. Win32 + GDI, no web engine inside; the window manners (Alt+drag, hotkey, pin, tray)
// follow Tiny Browser and Tiny Shell on purpose.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <iphlpapi.h>
#include <strsafe.h>
#include <wincodec.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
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
constexpr int kBoardWindow = kBoard + kBorder * 2;
constexpr int kMenuWidth = kCell * 2 + 2 + 5 + 1;
constexpr int kWindowWidth = kBoardWindow + kMenuWidth;
constexpr int kWindowHeight = kBoardWindow;
// The board's 2 px right frame is the same colour as the menu, so the strip reads 42 px wide.
constexpr int kMenuVisualX = kBoardWindow - kBorder;
constexpr int kMenuVisualWidth = kMenuWidth + kBorder;
constexpr int kMenuItems = 4;
constexpr int kMenuIcon = 16;
constexpr uint32_t kMenuIconLight = 0xFFFFFFFF;
// Temporary style switch: true paints the light icon pixels in the menu brown.
constexpr bool kMenuIconBrown = false;
constexpr int kMenuNiche = 24;
constexpr int kMenuNicheX = kMenuVisualX + 8;
constexpr int kMenuNicheTop = 12;
constexpr int kMenuNicheGap = 4;
constexpr int kMenuNicheStride = kMenuNiche + kMenuNicheGap;
constexpr int kMargin = 24;

constexpr UINT kTrayId = 1;
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kCommandShow = WM_APP + 2;
constexpr UINT kHotkeyToggle = 1;
constexpr UINT kBlinkTimer = 2;
constexpr UINT kBlinkMs = 500;
constexpr UINT kLobbyTimer = 3;
constexpr UINT kLobbyMs = 1000;
constexpr UINT kLobbyRollbackMs = 50;
constexpr UINT kNetTimer = 4;
constexpr UINT kNetMs = 100;
constexpr UINT kSearchTimer = 5;
constexpr UINT kSearchMs = 300;
constexpr u_short kDiscoveryPort = 45871;
constexpr u_short kGamePort = 45872;
constexpr uint32_t kNetMagic = 0x54434853;
constexpr uint64_t kPeerTimeoutMs = 3000;
constexpr uint64_t kAbandonTimeoutMs = 60000;
constexpr uint64_t kConnectTimeoutMs = 2500;

constexpr uint8_t kNetBeacon = 1;
constexpr uint8_t kNetStart = 2;
constexpr uint8_t kNetState = 3;
constexpr uint8_t kNetMove = 4;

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
constexpr uint32_t kColourPlaqueFace = 0xFFF0E6D2;
constexpr uint32_t kColourPlaqueShade = 0xFFD9C9A9;
constexpr uint32_t kColourPlaqueLight = 0xFFFFF8E8;
constexpr uint32_t kColourPlaqueWood = 0xFFC69A6E;
constexpr uint32_t kColourPlaqueGrain = 0xFF8C653F;
constexpr uint32_t kColourMenuActive = 0xFF5A4230;
constexpr uint32_t kColourMenuAccent = 0xFFF2EFE2;
constexpr uint32_t kColourMenuEdge = 0xFF1A1A14;
constexpr uint32_t kColourMenuFrame = 0xFFB58863;
constexpr uint32_t kColourMenuWell = 0xFF3A281B;
constexpr uint32_t kColourMenuPattern = 0xFF3E2B1E;
constexpr uint32_t kColourMenuInactive = 0xFFAEAA97;
constexpr uint32_t kColourMenuHover = 0xFF4F3826;

uint32_t g_frame[kWindowWidth * kWindowHeight];
int g_windowWidth = kWindowWidth;

uint32_t Blend(uint32_t dst, uint32_t src, int alpha) {
  const int weight = std::clamp(alpha, 0, 255);
  const int inverse = 255 - weight;
  const int r = (((src >> 16) & 0xFF) * weight + ((dst >> 16) & 0xFF) * inverse) / 255;
  const int g = (((src >> 8) & 0xFF) * weight + ((dst >> 8) & 0xFF) * inverse) / 255;
  const int b = ((src & 0xFF) * weight + (dst & 0xFF) * inverse) / 255;
  return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

void Pixel(int x, int y, uint32_t colour) {
  if (x < 0 || y < 0 || x >= kWindowWidth || y >= kWindowHeight) return;
  g_frame[y * kWindowWidth + x] = colour;
}

void BlendPixel(int x, int y, uint32_t colour, int alpha) {
  if (x < 0 || y < 0 || x >= kWindowWidth || y >= kWindowHeight) return;
  g_frame[y * kWindowWidth + x] = Blend(g_frame[y * kWindowWidth + x], colour, alpha);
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

// A position is dead when neither side can ever checkmate. Kings only, a lone bishop or knight,
// or bishops that all live on one colour square.
bool InsufficientMaterial(const Position& position) {
  int knights = 0;
  int bishops = 0;
  int others = 0;
  int bishopColour = -1;
  bool sameColour = true;
  for (int square = 0; square < 64; ++square) {
    const int piece = position.board[square];
    if (!piece || TypeOf(piece) == kKing) continue;
    const int type = TypeOf(piece);
    if (type == kBishop) {
      ++bishops;
      const int colour = (square / 8 + square % 8) & 1;
      if (bishopColour < 0) {
        bishopColour = colour;
      } else if (colour != bishopColour) {
        sameColour = false;
      }
    } else if (type == kKnight) {
      ++knights;
    } else {
      ++others;
    }
  }
  if (others) return false;
  if (bishops + knights <= 1) return true;
  return bishops == 2 && knights == 0 && sameColour;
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
enum class Screen { Lobby, Searching, Game };

Position g_position = InitialPosition();
Position g_lobbyPosition = InitialPosition();
std::vector<Move> g_lobbyHistory;
std::vector<Position> g_lobbyStates;
bool g_lobbyRollingBack = false;
int g_lobbyHalfmove = 0;
std::mt19937 g_lobbyRng(std::random_device{}());
std::vector<Move> g_legal;
std::vector<Move> g_selectedMoves;
int g_selected = -1;
int g_lastFrom = -1;
int g_lastTo = -1;
int g_checkSquare = -1;
bool g_inCheck = false;
GameState g_state = GameState::Playing;
Screen g_screen = Screen::Lobby;
bool g_blink = false;
bool g_watchSearch = false;
int g_menuPressed = -1;
int g_menuHover = -1;

#pragma pack(push, 1)
struct NetPacket {
  uint32_t magic;
  uint8_t type;
  uint8_t free;
  uint8_t result;
  uint8_t reserved;
  uint32_t id;
  uint32_t hostId;
  uint32_t guestId;
  uint32_t gameId;
  uint16_t tcpPort;
  uint16_t reserved2;
  uint64_t freeMs;
  Position position;
  int8_t lastFrom;
  int8_t lastTo;
  uint8_t moveFrom;
  uint8_t moveTo;
  uint8_t movePromo;
  uint8_t halfmove;
  uint8_t reserved3[3];
};
#pragma pack(pop)

struct PeerInfo {
  uint32_t id = 0;
  sockaddr_in address{};
  uint16_t tcpPort = 0;
  bool free = false;
  bool direct = false;
  uint64_t freeMs = 0;
  uint32_t gameId = 0;
  uint32_t hostId = 0;
  uint32_t guestId = 0;
  uint32_t gameHostSent = 0;
  Position position{};
  int lastFrom = -1;
  int lastTo = -1;
  uint8_t result = 0;
  uint64_t seen = 0;
};

enum class NetRole { None, Host, Guest };

bool g_multiInstance = false;
uint32_t g_instanceId = 0;
uint16_t g_tcpPort = kGamePort;
bool g_netReady = false;
SOCKET g_netListen = INVALID_SOCKET;
SOCKET g_netUdp = INVALID_SOCKET;
SOCKET g_netGame = INVALID_SOCKET;
SOCKET g_netConnecting = INVALID_SOCKET;
uint32_t g_netConnectingId = 0;
uint64_t g_netConnectingSince = 0;
std::vector<uint8_t> g_netBuffer;
std::map<uint32_t, PeerInfo> g_peers;
bool g_inPool = false;
bool g_poolFree = false;
uint64_t g_poolSince = 0;
uint64_t g_lastBeacon = 0;
NetRole g_netRole = NetRole::None;
bool g_inGame = false;
bool g_myWhite = true;
uint32_t g_gameId = 0;
uint32_t g_netPeerId = 0;
uint64_t g_netPeerSeen = 0;
bool g_disconnected = false;
uint64_t g_disconnectedAt = 0;
uint8_t g_result = 0;
bool g_resultAbandon = false;
uint8_t g_halfmove = 0;
bool g_watching = false;
uint32_t g_watchGameId = 0;
Position g_watchPosition{};
int g_watchLastFrom = -1;
int g_watchLastTo = -1;
uint8_t g_watchResult = 0;
uint32_t g_watchHostId = 0;
uint32_t g_watchGuestId = 0;
bool g_observeList = false;
int g_lastPeerCount = -1;
int g_searchDots = 0;
std::string g_ipOctets[4];
int g_ipField = 0;
bool g_caretOn = true;
bool g_directMode = false;
std::string g_directPeerIp;
uint32_t g_directPeerId = 0;
uint64_t g_directPeerAge = 0;
uint64_t g_directSince = 0;
bool g_directPeerReady = false;
std::map<uint32_t, uint64_t> g_badPeers;

bool g_pinned = true;
bool g_hasSavedPosition = false;
int g_savedX = 0;
int g_savedY = 0;

HWND g_window = nullptr;
HINSTANCE g_instance = nullptr;
std::wstring g_settingsPath;

IWICImagingFactory* g_wic = nullptr;
uint32_t g_art[2][6][kCell * kCell] = {};
uint32_t g_menuArt[kMenuItems][kMenuIcon * kMenuIcon] = {};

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

void IpSetText(const std::string& text);
std::string IpText();
bool IpAny();

int ReadSettingInt(const wchar_t* key, int fallback) {
  return GetPrivateProfileIntW(kSettingsSection, key, fallback, g_settingsPath.c_str());
}

void WriteSettingInt(const wchar_t* key, int value) {
  wchar_t text[24] = {};
  wsprintfW(text, L"%d", value);
  WritePrivateProfileStringW(kSettingsSection, key, text, g_settingsPath.c_str());
}

void WriteSetting(const wchar_t* key, const std::wstring& value) {
  WritePrivateProfileStringW(kSettingsSection, key, value.c_str(), g_settingsPath.c_str());
}

std::string NarrowAscii(const std::wstring& text) {
  std::string result;
  result.reserve(text.size());
  for (wchar_t c : text) {
    if (c >= 0 && c < 128) result.push_back((char)c);
  }
  return result;
}

std::wstring WidenAscii(const std::string& text) {
  return std::wstring(text.begin(), text.end());
}

void LoadOptions() {
  g_pinned = ReadSettingInt(L"Pinned", 1) != 0;

  const std::wstring peer = ReadSetting(L"PeerIP", L"");
  if (!peer.empty()) IpSetText(NarrowAscii(peer));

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
  if (IpAny()) WriteSetting(L"PeerIP", WidenAscii(IpText()));
}

void SavePosition() {
  if (!g_window) return;
  RECT rect{};
  GetWindowRect(g_window, &rect);
  WriteSettingInt(L"WindowX", rect.left);
  WriteSettingInt(L"WindowY", rect.top);
}

// -------------------------------------------------------------------------------------------------
// Art loading
// -------------------------------------------------------------------------------------------------

bool LoadPng(int resourceId, int expectedSize, uint32_t* pixels) {
  HRSRC resource = FindResourceW(g_instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
  if (!resource) return false;
  const DWORD resourceSize = SizeofResource(g_instance, resource);
  HGLOBAL handle = LoadResource(g_instance, resource);
  void* data = handle ? LockResource(handle) : nullptr;
  if (!data || !resourceSize) return false;

  IWICStream* stream = nullptr;
  IWICBitmapDecoder* decoder = nullptr;
  IWICBitmapFrameDecode* frame = nullptr;
  IWICFormatConverter* converter = nullptr;
  bool loaded = false;

  if (SUCCEEDED(g_wic->CreateStream(&stream)) &&
      SUCCEEDED(stream->InitializeFromMemory((BYTE*)data, resourceSize)) &&
      SUCCEEDED(g_wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad,
                                               &decoder)) &&
      SUCCEEDED(decoder->GetFrame(0, &frame))) {
    UINT width = 0;
    UINT height = 0;
    if (SUCCEEDED(frame->GetSize(&width, &height)) && width == (UINT)expectedSize &&
        height == (UINT)expectedSize &&
        SUCCEEDED(g_wic->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA,
                                        WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom))) {
      loaded = SUCCEEDED(converter->CopyPixels(nullptr, expectedSize * 4,
                                               expectedSize * expectedSize * 4,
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
      if (!LoadPng(ids[side][type], kCell, g_art[side][type])) return false;
    }
  }
  static const int menuIds[kMenuItems] = {IDR_MENU_SWORDS, IDR_MENU_EYE, IDR_MENU_SETTINGS,
                                          IDR_MENU_POWER};
  for (int index = 0; index < kMenuItems; ++index) {
    if (!LoadPng(menuIds[index], kMenuIcon, g_menuArt[index])) return false;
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

// -------------------------------------------------------------------------------------------------
// Lobby text and shapes
// -------------------------------------------------------------------------------------------------

// 5x7 lowercase pixel font. Bit 4 is the leftmost pixel of each row.
constexpr uint8_t kFont5x7[26][7] = {
    {0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F},  // a
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E},  // b
    {0x00, 0x00, 0x0E, 0x11, 0x10, 0x11, 0x0E},  // c
    {0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F},  // d
    {0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E},  // e
    {0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08},  // f
    {0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E},  // g
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11},  // h
    {0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E},  // i
    {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C},  // j
    {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},  // k
    {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // l
    {0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11},  // m
    {0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11},  // n
    {0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E},  // o
    {0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10},  // p
    {0x00, 0x00, 0x0D, 0x13, 0x0F, 0x01, 0x01},  // q
    {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10},  // r
    {0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E},  // s
    {0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06},  // t
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D},  // u
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04},  // v
    {0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A},  // w
    {0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11},  // x
    {0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E},  // y
    {0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F},  // z
};

constexpr uint8_t kFontDigits5x7[10][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},  // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},  // 1
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},  // 2
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},  // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},  // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},  // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},  // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},  // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},  // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},  // 9
};

constexpr uint8_t kFontPeriod5x7[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04};
constexpr uint8_t kFontUnderscore5x7[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F};

const uint8_t* Glyph5x7(char c) {
  static const uint8_t blank[7] = {};
  if (c >= 'a' && c <= 'z') return kFont5x7[c - 'a'];
  if (c >= '0' && c <= '9') return kFontDigits5x7[c - '0'];
  if (c == '.') return kFontPeriod5x7;
  if (c == '_') return kFontUnderscore5x7;
  return blank;
}

int Text5x7Width(const char* text) {
  int characters = 0;
  while (*text++) ++characters;
  return characters ? characters * 6 - 1 : 0;
}

void DrawText5x7(const char* text, int x, int y, uint32_t colour, bool vertical) {
  int index = 0;
  for (const char* p = text; *p; ++p, ++index) {
    const uint8_t* glyph = Glyph5x7(*p);
    for (int row = 0; row < 7; ++row) {
      for (int column = 0; column < 5; ++column) {
        if (!(glyph[row] & (1u << (4 - column)))) continue;
        if (vertical) {
          Pixel(x + (6 - row), y + index * 6 + column, colour);
        } else {
          Pixel(x + index * 6 + column, y + row, colour);
        }
      }
    }
  }
}

void DrawPlaqueDiamond(int x, int y) {
  Fill(x + 2, y, 1, 1, kColourMenuFrame);
  Fill(x + 1, y + 1, 3, 1, kColourMenuFrame);
  Fill(x, y + 2, 5, 1, kColourMenuFrame);
  Fill(x + 1, y + 3, 3, 1, kColourMenuFrame);
  Fill(x + 2, y + 4, 1, 1, kColourMenuFrame);
}

void DrawLobbyPlaque() {
  constexpr int kPlaqueWidth = kCell * 5;
  constexpr int kPlaqueHeight = kCell + 4;
  const int x = kBorder + (kBoard - kPlaqueWidth) / 2;
  const int y = kBorder + (kBoard - kPlaqueHeight) / 2;

  Fill(x, y, kPlaqueWidth, kPlaqueHeight, kColourMenuEdge);

  Fill(x + 1, y + 1, 1, kPlaqueHeight - 2, kColourPlaqueWood);
  Fill(x + 2, y + 1, 1, kPlaqueHeight - 2, kColourPlaqueGrain);
  Fill(x + kPlaqueWidth - 3, y + 1, 1, kPlaqueHeight - 2, kColourPlaqueGrain);
  Fill(x + kPlaqueWidth - 2, y + 1, 1, kPlaqueHeight - 2, kColourPlaqueWood);

  Fill(x + 1, y + 1, kPlaqueWidth - 2, 1, kColourPlaqueWood);
  Fill(x + 1, y + 2, kPlaqueWidth - 2, 1, kColourPlaqueGrain);
  Fill(x + 1, y + kPlaqueHeight - 3, kPlaqueWidth - 2, 1, kColourPlaqueGrain);
  Fill(x + 1, y + kPlaqueHeight - 2, kPlaqueWidth - 2, 1, kColourPlaqueWood);

  Fill(x + 3, y + 3, kPlaqueWidth - 6, 1, kColourMenuAccent);
  Fill(x + 3, y + kPlaqueHeight - 4, kPlaqueWidth - 6, 1, kColourMenuAccent);
  Fill(x + 3, y + 3, 1, kPlaqueHeight - 6, kColourMenuAccent);
  Fill(x + kPlaqueWidth - 4, y + 3, 1, kPlaqueHeight - 6, kColourMenuAccent);

  Fill(x + 4, y + 4, kPlaqueWidth - 8, kPlaqueHeight - 8, kColourPlaqueFace);
  Fill(x + 4, y + 4, kPlaqueWidth - 8, 1, kColourPlaqueShade);
  Fill(x + 4, y + 4, 1, kPlaqueHeight - 8, kColourPlaqueShade);
  Fill(x + 4, y + kPlaqueHeight - 5, kPlaqueWidth - 8, 1, kColourPlaqueLight);
  Fill(x + kPlaqueWidth - 5, y + 4, 1, kPlaqueHeight - 8, kColourPlaqueLight);

  DrawPlaqueDiamond(x + 6, y + 7);
  DrawPlaqueDiamond(x + kPlaqueWidth - 11, y + 7);

  const char* text = "tinychess";
  const int textWidth = Text5x7Width(text);
  const int textX = x + (kPlaqueWidth - textWidth + 1) / 2 - 1;
  const int textY = y + (kPlaqueHeight - 7 + 1) / 2 - 1;
  // He asked for the whole word 1 px higher and 1 px left, and only the leading t 1 px right within it.
  DrawText5x7("t", textX + 1, textY, kColourBorder, false);
  DrawText5x7(text + 1, textX + 6, textY, kColourBorder, false);
}

// The menu icons are 16x16 PNG art (cream pixel drawing on transparency), embedded as RCDATA.
void DrawMenuArt(int index, int x, int y) {
  const uint32_t* art = g_menuArt[index];
  for (int row = 0; row < kMenuIcon; ++row) {
    for (int column = 0; column < kMenuIcon; ++column) {
      uint32_t colour = art[row * kMenuIcon + column];
      const int alpha = (int)(colour >> 24);
      if (alpha) {
        if (kMenuIconBrown && (colour & 0xFFFFFF) != (kColourMenuEdge & 0xFFFFFF)) {
          colour = (colour & 0xFF000000) | (kColourBorder & 0xFFFFFF);
        }
        BlendPixel(x + column, y + row, colour, alpha);
      }
    }
  }
}

void DrawSideMenu() {
  if (g_windowWidth <= kBoardWindow) return;
  Fill(kMenuVisualX + kBorder, 0, kMenuVisualWidth - kBorder, kWindowHeight, kColourBorder);
  Fill(kMenuVisualX + kBorder, kBorder, kMenuVisualWidth - 2 * kBorder, kBoard, kColourDark);

  const int wellX = kMenuNicheX - 3;
  const int wellY = kMenuNicheTop - 4;
  const int wellW = kMenuNiche + 6;
  const int wellH = (kMenuItems - 1) * kMenuNicheStride + kMenuNiche + 8;

  Fill(wellX, wellY, wellW, 1, kColourMenuEdge);
  Fill(wellX, wellY, 1, wellH, kColourMenuEdge);
  Fill(wellX, wellY + wellH - 1, wellW, 1, kColourMenuAccent);
  Fill(wellX + wellW - 1, wellY, 1, wellH, kColourMenuAccent);
  Fill(wellX + 1, wellY + 1, wellW - 2, wellH - 2, kColourBorder);

  for (int index = 0; index < kMenuItems; ++index) {
    const int x = kMenuNicheX;
    const int y = kMenuNicheTop + index * kMenuNicheStride;

    for (int band = 0; band < 3; ++band) {
      const uint32_t colour = band == 1 ? kMenuIconLight : kColourMenuEdge;
      Fill(x, y + band, kMenuNiche, 1, colour);
      Fill(x, y + kMenuNiche - 1 - band, kMenuNiche, 1, colour);
      Fill(x + band, y, 1, kMenuNiche, colour);
      Fill(x + kMenuNiche - 1 - band, y, 1, kMenuNiche, colour);
    }

    Fill(x + 3, y + 3, kMenuNiche - 6, kMenuNiche - 6, kColourDark);

    DrawMenuArt(index, x + 4, y + 4);
  }
}

int ViewSquare(int square) {
  if (g_screen != Screen::Game || g_myWhite) return square;
  return (7 - square / 8) * 8 + (7 - square % 8);
}

bool PlayerWon(uint8_t result) {
  if (result == 0 || result == 3) return false;
  return (result == 1) == g_myWhite;
}

std::string ResultLine(bool watched) {
  const uint8_t result = watched ? g_watchResult : g_result;
  if (result == 0) return {};
  if (result == 3) return "tablas";
  if (!watched) {
    if (PlayerWon(result)) return g_resultAbandon ? "rival se fue" : "ganaste";
    return "perdiste";
  }
  return result == 1 ? "ganan blancas" : "ganan negras";
}

void ShowChessWindow();
void UpdateTrayTip();
void StartLobbyDemo();
void StopLobbyDemo();
bool IsMyTurn();

void DrawResultPanel() {
  const bool watched = g_screen == Screen::Searching && g_watching;
  if (g_screen != Screen::Game && !watched) return;
  const uint8_t result = watched ? g_watchResult : g_result;
  if (result == 0) return;
  const std::string line = ResultLine(watched);
  const int width = Text5x7Width(line.c_str()) + 12;
  const int x = (kBoardWindow - width) / 2;
  const int y = (kBoardWindow - 22) / 2;
  Fill(x, y, width, 22, kColourMenuEdge);
  Fill(x + 1, y + 1, width - 2, 20, kColourPlaqueFace);
  DrawText5x7(line.c_str(), x + 6, y + 7, kColourBorder, false);
}

std::string IpText() {
  std::string text;
  for (int octet = 0; octet < 4; ++octet) {
    if (octet) text.push_back('.');
    text += g_ipOctets[octet];
  }
  return text;
}

bool IpAny() {
  for (const std::string& octet : g_ipOctets) {
    if (!octet.empty()) return true;
  }
  return false;
}

void IpSetText(const std::string& text) {
  for (std::string& octet : g_ipOctets) octet.clear();
  g_ipField = 0;
  for (char c : text) {
    if (c == '.') {
      if (g_ipField < 3) ++g_ipField;
    } else if (c >= '0' && c <= '9') {
      if (g_ipOctets[g_ipField].size() < 3) g_ipOctets[g_ipField].push_back(c);
    }
  }
}

std::string IpDisplay() {
  std::string display;
  for (int octet = 0; octet < 4; ++octet) {
    if (octet) display.push_back('.');
    display += g_ipOctets[octet];
    if (octet == g_ipField) {
      if (g_ipOctets[octet].size() < 3) display.append(3 - g_ipOctets[octet].size(), '_');
    } else if (g_ipOctets[octet].empty()) {
      display += "___";
    }
  }
  return display;
}

bool ParseIp(std::string& out) {
  int values[4] = {};
  for (int octet = 0; octet < 4; ++octet) {
    const std::string& part = g_ipOctets[octet];
    if (part.empty() || part.size() > 3) return false;
    int value = 0;
    for (char c : part) {
      if (c < '0' || c > '9') return false;
      value = value * 10 + (c - '0');
    }
    if (value > 255) return false;
    values[octet] = value;
  }
  char text[20] = {};
  std::snprintf(text, sizeof(text), "%d.%d.%d.%d", values[0], values[1], values[2], values[3]);
  out = text;
  return true;
}

void IpChanged() {
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void IpAppendDigit(char digit) {
  if (digit < '0' || digit > '9') return;
  if (g_ipOctets[g_ipField].size() >= 3) {
    if (g_ipField >= 3) return;
    ++g_ipField;
  }
  g_ipOctets[g_ipField].push_back(digit);
  IpChanged();
}

void IpAppendDot() {
  if (g_ipField >= 3) return;
  ++g_ipField;
  IpChanged();
}

void IpBackspace() {
  if (!g_ipOctets[g_ipField].empty()) {
    g_ipOctets[g_ipField].pop_back();
  } else if (g_ipField > 0) {
    --g_ipField;
  }
  IpChanged();
}

void IpMoveField(int delta, bool wrap) {
  int next = g_ipField + delta;
  if (wrap) {
    next = (next + 4) % 4;
  } else if (next < 0) {
    next = 0;
  } else if (next > 3) {
    next = 3;
  }
  if (next == g_ipField) return;
  g_ipField = next;
  IpChanged();
}

void DrawSearchPanel() {
  if (g_screen != Screen::Searching || g_observeList || g_watching) return;
  const char* base = g_directMode ? "conectando" : "buscando";
  char title[24] = {};
  std::snprintf(title, sizeof(title), "%s%.*s", base, g_searchDots, "...");
  const int width = Text5x7Width("___.___.___.___") + 12;
  const int height = 42;
  const int x = (kBoardWindow - width) / 2;
  const int y = (kBoardWindow - height) / 2;
  Fill(x, y, width, height, kColourMenuEdge);
  Fill(x + 1, y + 1, width - 2, height - 2, kColourPlaqueFace);
  DrawText5x7(title, x + 6, y + 6, kColourBorder, false);
  const std::string mask = IpDisplay();
  DrawText5x7(mask.c_str(), x + 6, y + 22, kColourBorder, false);

  if (g_caretOn && !g_directMode) {
    std::string prefix;
    for (int octet = 0; octet < g_ipField; ++octet) {
      if (octet) prefix.push_back('.');
      prefix += g_ipOctets[octet].empty() ? "___" : g_ipOctets[octet];
    }
    if (g_ipField > 0) prefix.push_back('.');
    int caretX = x + 6 + Text5x7Width(prefix.c_str());
    if (!g_ipOctets[g_ipField].empty()) caretX += Text5x7Width(g_ipOctets[g_ipField].c_str());
    Fill(caretX - 1, y + 21, 2, 8, kColourBorder);
  }
}

void CollectGameList(std::vector<uint32_t>& games) {
  games.clear();
  const uint64_t now = GetTickCount64();
  for (const auto& entry : g_peers) {
    const PeerInfo& peer = entry.second;
    if (peer.seen + kPeerTimeoutMs < now) continue;
    if (!peer.gameId || peer.gameHostSent != peer.id) continue;
    if (peer.result) continue;
    games.push_back(peer.gameId);
  }
}

int ObserveRowAt(int x, int y, uint32_t& gameId) {
  std::vector<uint32_t> games;
  CollectGameList(games);
  if (games.empty()) return -1;
  const int left = 10;
  const int right = kBoardWindow - 10;
  const int top = 28;
  const int rowHeight = 12;
  if (x < left || x >= right || y < top) return -1;
  const int row = (y - top) / rowHeight;
  if (row < 0 || row >= (int)games.size() || row >= 8) return -1;
  gameId = games[row];
  return row;
}

void DrawObserveList() {
  if (!g_observeList || g_screen != Screen::Searching) return;
  std::vector<uint32_t> games;
  CollectGameList(games);
  const int panelX = 8;
  const int panelY = 10;
  const int panelW = kBoardWindow - 16;
  const int panelH = 112;
  Fill(panelX, panelY, panelW, panelH, kColourMenuEdge);
  Fill(panelX + 2, panelY + 2, panelW - 4, panelH - 4, kColourPlaqueFace);
  DrawText5x7("partidas", panelX + 8, panelY + 7, kColourBorder, false);
  if (games.empty()) {
    DrawText5x7("sin partidas", panelX + 8, panelY + 24, kColourBorder, false);
    return;
  }
  for (size_t row = 0; row < games.size() && row < 8; ++row) {
    uint32_t host = 0;
    uint32_t guest = 0;
    const auto it = std::find_if(g_peers.begin(), g_peers.end(), [&](const auto& entry) {
      return entry.second.gameId == games[row];
    });
    if (it != g_peers.end()) {
      host = it->second.hostId;
      guest = it->second.guestId;
    }
    char line[32] = {};
    std::snprintf(line, sizeof(line), "%04x vs %04x", host, guest);
    DrawText5x7(line, panelX + 8, panelY + 20 + (int)row * 12, kColourBorder, false);
  }
}

void WatchGame(uint32_t gameId) {
  for (const auto& entry : g_peers) {
    const PeerInfo& peer = entry.second;
    if (peer.gameId != gameId) continue;
    g_watching = true;
    g_observeList = false;
    g_watchGameId = gameId;
    g_watchPosition = peer.position;
    g_watchLastFrom = peer.lastFrom;
    g_watchLastTo = peer.lastTo;
    g_watchResult = peer.result;
    g_watchHostId = peer.hostId;
    g_watchGuestId = peer.guestId;
    if (g_window) InvalidateRect(g_window, nullptr, FALSE);
    return;
  }
}

void PaintBoard() {
  Fill(0, 0, kWindowWidth, kWindowHeight, kColourBorder);
  Fill(kBoardWindow, 0, kMenuWidth, kWindowHeight, kColourBorder);

  const uint32_t frameColour =
      g_screen == Screen::Game
          ? (g_state == GameState::Checkmate
                 ? kColourMate
                 : (g_state == GameState::Stalemate ? kColourDraw : kColourBorder))
          : kColourBorder;
  Fill(0, 0, kBoardWindow, kBorder, frameColour);
  Fill(0, kBoardWindow - kBorder, kBoardWindow, kBorder, frameColour);
  Fill(0, 0, kBorder, kBoardWindow, frameColour);
  Fill(kBoardWindow - kBorder, kBorder, kBorder, kBoard,
       g_windowWidth > kBoardWindow ? kColourDark : frameColour);

  const bool invert = g_screen == Screen::Searching && g_blink;
  for (int row = 0; row < 8; ++row) {
    for (int column = 0; column < 8; ++column) {
      const bool lightSquare = ((row + column) % 2 == 0) != invert;
      Fill(kBorder + column * kCell, kBorder + row * kCell, kCell, kCell,
           lightSquare ? kColourLight : kColourDark);
    }
  }

  const bool watching = g_screen == Screen::Searching && g_watching;
  if (g_screen == Screen::Game || watching) {
    const int lastFrom = watching ? g_watchLastFrom : g_lastFrom;
    const int lastTo = watching ? g_watchLastTo : g_lastTo;
    if (lastFrom >= 0) DrawSquareTint(ViewSquare(lastFrom), kColourLast, 55);
    if (lastTo >= 0) DrawSquareTint(ViewSquare(lastTo), kColourLast, 55);
    if (!watching) {
      if (g_inCheck && g_checkSquare >= 0) DrawSquareTint(ViewSquare(g_checkSquare), kColourCheck, 80);
      if (g_selected >= 0) DrawSquareTint(ViewSquare(g_selected), kColourSelect, 65);
    }
  }

  const bool showBoard = g_screen == Screen::Game || g_screen == Screen::Lobby || g_screen == Screen::Searching;
  if (showBoard) {
    const Position* shown = &g_position;
    if (g_screen == Screen::Lobby) shown = &g_lobbyPosition;
    else if (g_screen == Screen::Searching) shown = g_watching ? &g_watchPosition : &g_lobbyPosition;
    for (int square = 0; square < 64; ++square) {
      const int piece = shown->board[square];
      if (piece) DrawPiece(ViewSquare(square), piece);
    }
  }

  if (g_screen == Screen::Game) {
    if (g_selected >= 0) DrawSquareRing(ViewSquare(g_selected), kColourSelect, 255);

    bool drawn[64] = {};
    for (const Move& move : g_selectedMoves) {
      if (drawn[move.to]) continue;
      drawn[move.to] = true;
      const bool capture = g_position.board[move.to] != 0 || move.ep;
      DrawTargetDot(ViewSquare(move.to), kColourDot, capture ? 190 : 210, capture);
    }
  }

  if (g_screen == Screen::Lobby) DrawLobbyPlaque();
  DrawResultPanel();
  DrawSearchPanel();
  DrawObserveList();
  DrawSideMenu();
}

void Present(HWND window) {
  PaintBoard();
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = kWindowWidth;
  info.bmiHeader.biHeight = -kWindowHeight;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  HDC dc = GetDC(window);
  if (!dc) return;
  StretchDIBits(dc, 0, 0, g_windowWidth, kWindowHeight, 0, 0, g_windowWidth, kWindowHeight, g_frame,
                &info, DIB_RGB_COLORS, SRCCOPY);
  ReleaseDC(window, dc);
}

void SetBoardOnly(bool boardOnly) {
  const int width = boardOnly ? kBoardWindow : kWindowWidth;
  if (width == g_windowWidth) return;
  g_windowWidth = width;
  if (!g_window) return;
  RECT rect{};
  GetWindowRect(g_window, &rect);
  SetWindowPos(g_window, nullptr, rect.left, rect.top, g_windowWidth, kWindowHeight,
               SWP_NOZORDER | SWP_NOACTIVATE);
  InvalidateRect(g_window, nullptr, FALSE);
}

// -------------------------------------------------------------------------------------------------
// Game flow
// -------------------------------------------------------------------------------------------------

std::wstring StatusLine() {
  if (g_screen == Screen::Lobby) return L"Tiny Chess — partida, observar u opciones";
  if (g_screen == Screen::Searching) {
    if (!g_netReady) return L"Tiny Chess — no pude abrir la red";
    if (g_directMode) return L"Tiny Chess — conectando…";
    if (g_watching) return L"Tiny Chess — observando partida…";
    if (g_observeList) return L"Tiny Chess — elige una partida";
    wchar_t suffix[32] = {};
    StringCchPrintfW(suffix, ARRAYSIZE(suffix), L" (%d en la red)", (int)g_peers.size());
    const std::wstring base = g_watchSearch ? L"Tiny Chess — buscando partidas para observar…"
                                            : L"Tiny Chess — buscando partida…";
    return base + suffix;
  }
  if (g_inGame) {
    if (g_result == 3) return L"Tiny Chess — tablas";
    if (g_result) return L"Tiny Chess — partida terminada";
    if (g_disconnected) return L"Tiny Chess — rival desconectado…";
    std::wstring text = g_myWhite ? L"Tiny Chess — juegas blancas" : L"Tiny Chess — juegas negras";
    if (IsMyTurn()) text += L" (tu turno)";
    return text;
  }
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

void ResetLobbyDemo() {
  g_lobbyPosition = InitialPosition();
  g_lobbyHistory.clear();
  g_lobbyStates.clear();
  g_lobbyRollingBack = false;
  g_lobbyHalfmove = 0;
}

bool LobbyGameOver() {
  if (InsufficientMaterial(g_lobbyPosition)) return true;
  if (g_lobbyHalfmove >= 100) return true;
  return LegalMoves(g_lobbyPosition).empty();
}

void BeginLobbyRollback() {
  if (g_lobbyRollingBack) return;
  g_lobbyRollingBack = true;
  if (g_window) SetTimer(g_window, kLobbyTimer, kLobbyRollbackMs, nullptr);
}

bool UndoLobbyDemo() {
  if (g_lobbyStates.empty()) return false;
  g_lobbyPosition = g_lobbyStates.back();
  g_lobbyStates.pop_back();
  if (!g_lobbyHistory.empty()) g_lobbyHistory.pop_back();
  return true;
}

void AdvanceLobbyDemo() {
  if (g_lobbyRollingBack) return;
  std::vector<Move> moves = LegalMoves(g_lobbyPosition);
  if (moves.empty()) {
    BeginLobbyRollback();
    return;
  }
  std::uniform_int_distribution<size_t> pick(0, moves.size() - 1);
  const Move move = moves[pick(g_lobbyRng)];
  const bool pawnMove = TypeOf(g_lobbyPosition.board[move.from]) == kPawn;
  const bool capture = g_lobbyPosition.board[move.to] != 0 || move.ep;
  g_lobbyStates.push_back(g_lobbyPosition);
  g_lobbyHistory.push_back(move);
  ApplyMove(g_lobbyPosition, move);
  g_lobbyHalfmove = (pawnMove || capture) ? 0 : g_lobbyHalfmove + 1;
  if (LobbyGameOver()) BeginLobbyRollback();
}

void StartLobbyDemo() {
  ResetLobbyDemo();
  if (g_window) SetTimer(g_window, kLobbyTimer, kLobbyMs, nullptr);
}

void StopLobbyDemo() {
  if (g_window) KillTimer(g_window, kLobbyTimer);
}

void TickLobbyDemo() {
  if (g_lobbyRollingBack) {
    if (!UndoLobbyDemo()) StartLobbyDemo();
    return;
  }
  AdvanceLobbyDemo();
}

// -------------------------------------------------------------------------------------------------
// LAN pool, host/guest sync and spectating
// -------------------------------------------------------------------------------------------------

bool NetInit() {
  if (g_netReady) return true;
  WSADATA wsa{};
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
  if (!g_instanceId) {
    g_instanceId = (uint32_t)(GetTickCount64() ^ ((uint64_t)GetCurrentProcessId() << 16));
    if (!g_instanceId) g_instanceId = 1;
  }

  g_netUdp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (g_netUdp != INVALID_SOCKET) {
    BOOL reuse = TRUE;
    BOOL broadcast = TRUE;
    setsockopt(g_netUdp, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
    setsockopt(g_netUdp, SOL_SOCKET, SO_BROADCAST, (const char*)&broadcast, sizeof(broadcast));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(kDiscoveryPort);
    address.sin_addr.s_addr = INADDR_ANY;
    if (bind(g_netUdp, (const sockaddr*)&address, sizeof(address)) == SOCKET_ERROR) {
      closesocket(g_netUdp);
      g_netUdp = INVALID_SOCKET;
    } else {
      u_long nonblocking = 1;
      ioctlsocket(g_netUdp, FIONBIO, &nonblocking);
    }
  }

  g_netListen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (g_netListen != INVALID_SOCKET) {
    BOOL reuse = TRUE;
    setsockopt(g_netListen, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(g_tcpPort);
    address.sin_addr.s_addr = INADDR_ANY;
    const bool bound = bind(g_netListen, (const sockaddr*)&address, sizeof(address)) != SOCKET_ERROR;
    const bool listening = bound && listen(g_netListen, 4) != SOCKET_ERROR;
    if (!listening) {
      closesocket(g_netListen);
      g_netListen = INVALID_SOCKET;
    } else {
      u_long nonblocking = 1;
      ioctlsocket(g_netListen, FIONBIO, &nonblocking);
    }
  }

  g_netReady = g_netUdp != INVALID_SOCKET;
  if (!g_netReady) {
    if (g_netListen != INVALID_SOCKET) closesocket(g_netListen);
    g_netListen = INVALID_SOCKET;
    WSACleanup();
    return false;
  }
  return true;
}

void CloseGameSocket() {
  if (g_netGame != INVALID_SOCKET) {
    closesocket(g_netGame);
    g_netGame = INVALID_SOCKET;
  }
  g_netBuffer.clear();
}

void EnableGameKeepalive(SOCKET socket) {
  if (socket == INVALID_SOCKET) return;
  tcp_keepalive keepalive{};
  keepalive.onoff = 1;
  keepalive.keepalivetime = 10000;
  keepalive.keepaliveinterval = 3000;
  DWORD bytes = 0;
  WSAIoctl(socket, SIO_KEEPALIVE_VALS, &keepalive, sizeof(keepalive), nullptr, 0, &bytes, nullptr,
           nullptr);
}

void SendPacket(SOCKET socket, const NetPacket& packet) {
  if (socket == INVALID_SOCKET) return;
  u_long blocking = 0;
  ioctlsocket(socket, FIONBIO, &blocking);
  send(socket, (const char*)&packet, (int)sizeof(packet), 0);
  u_long nonblocking = 1;
  ioctlsocket(socket, FIONBIO, &nonblocking);
}

void SendBeacon() {
  if (g_netUdp == INVALID_SOCKET || !g_inPool) return;
  const uint64_t now = GetTickCount64();
  NetPacket packet{};
  packet.magic = kNetMagic;
  packet.type = kNetBeacon;
  packet.id = g_instanceId;
  packet.free = g_poolFree ? 1 : 0;
  packet.reserved = g_directMode ? 1 : 0;
  packet.freeMs = g_directMode ? now - g_directSince : (g_poolFree ? now - g_poolSince : 0);
  packet.tcpPort = g_tcpPort;
  if (!g_poolFree && g_netRole == NetRole::Host && g_inGame) {
    packet.hostId = g_instanceId;
    packet.guestId = g_netPeerId;
    packet.gameId = g_gameId;
    packet.position = g_position;
    packet.lastFrom = (int8_t)g_lastFrom;
    packet.lastTo = (int8_t)g_lastTo;
    packet.result = g_result;
    packet.halfmove = g_halfmove;
  }

  sockaddr_in destination{};
  destination.sin_family = AF_INET;
  destination.sin_port = htons(kDiscoveryPort);
  destination.sin_addr.s_addr = INADDR_BROADCAST;
  sendto(g_netUdp, (const char*)&packet, sizeof(packet), 0, (const sockaddr*)&destination,
         sizeof(destination));
  InetPtonA(AF_INET, "127.0.0.1", &destination.sin_addr);
  sendto(g_netUdp, (const char*)&packet, sizeof(packet), 0, (const sockaddr*)&destination,
         sizeof(destination));

  if (g_directMode && !g_directPeerIp.empty()) {
    IN_ADDR peer{};
    if (InetPtonA(AF_INET, g_directPeerIp.c_str(), &peer) == 1) {
      destination.sin_addr = peer;
      sendto(g_netUdp, (const char*)&packet, sizeof(packet), 0, (const sockaddr*)&destination,
             sizeof(destination));
    }
  }

  ULONG size = 16 * 1024;
  for (int attempt = 0; attempt < 2; ++attempt) {
    std::vector<uint8_t> buffer(size);
    auto* adapters = (IP_ADAPTER_ADDRESSES*)buffer.data();
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                        GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_PREFIX;
    const ULONG result = GetAdaptersAddresses(AF_INET, flags, nullptr, adapters, &size);
    if (result == ERROR_BUFFER_OVERFLOW) continue;
    if (result != NO_ERROR) break;
    for (auto* adapter = adapters; adapter; adapter = adapter->Next) {
      if (adapter->OperStatus != IfOperStatusUp) continue;
      if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
      for (auto* unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next) {
        const sockaddr* address = unicast->Address.lpSockaddr;
        if (!address || address->sa_family != AF_INET) continue;
        const uint32_t ip = ntohl(((const sockaddr_in*)address)->sin_addr.s_addr);
        uint32_t mask = 0;
        if (unicast->OnLinkPrefixLength >= 32) {
          mask = 0xFFFFFFFFu;
        } else if (unicast->OnLinkPrefixLength > 0) {
          mask = 0xFFFFFFFFu << (32 - unicast->OnLinkPrefixLength);
        }
        const uint32_t broadcast = ip | ~mask;
        if (broadcast == ip) continue;
        destination.sin_addr.s_addr = htonl(broadcast);
        sendto(g_netUdp, (const char*)&packet, sizeof(packet), 0, (const sockaddr*)&destination,
               sizeof(destination));
      }
    }
    break;
  }

  g_lastBeacon = now;
}

void SendStart() {
  if (g_netGame == INVALID_SOCKET) return;
  NetPacket packet{};
  packet.magic = kNetMagic;
  packet.type = kNetStart;
  packet.id = g_instanceId;
  packet.hostId = g_instanceId;
  packet.guestId = g_netPeerId;
  packet.gameId = g_gameId;
  packet.position = g_position;
  packet.lastFrom = -1;
  packet.lastTo = -1;
  SendPacket(g_netGame, packet);
}

void TryDirectConnect() {
  std::string ip;
  if (!ParseIp(ip)) {
    MessageBeep(MB_ICONWARNING);
    return;
  }
  g_directMode = true;
  g_directPeerIp = ip;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  g_directPeerReady = false;
  g_directSince = GetTickCount64();
  g_poolFree = false;
  g_observeList = false;
  g_watching = false;
  g_searchDots = 0;
  g_lastBeacon = 0;

  IN_ADDR wanted{};
  if (InetPtonA(AF_INET, ip.c_str(), &wanted) == 1) {
    for (const auto& entry : g_peers) {
      if (!entry.second.direct) continue;
      if (entry.second.address.sin_addr.s_addr != wanted.s_addr) continue;
      g_directPeerReady = true;
      g_directPeerId = entry.first;
      g_directPeerAge = entry.second.freeMs;
      break;
    }
  }

  WriteSetting(L"PeerIP", WidenAscii(IpText()));
  SendBeacon();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void SendState() {
  if (g_netGame == INVALID_SOCKET || g_netRole != NetRole::Host) return;
  NetPacket packet{};
  packet.magic = kNetMagic;
  packet.type = kNetState;
  packet.id = g_instanceId;
  packet.hostId = g_instanceId;
  packet.guestId = g_netPeerId;
  packet.gameId = g_gameId;
  packet.position = g_position;
  packet.lastFrom = (int8_t)g_lastFrom;
  packet.lastTo = (int8_t)g_lastTo;
  packet.result = g_result;
  packet.halfmove = g_halfmove;
  SendPacket(g_netGame, packet);
}

void SendMove(const Move& move) {
  if (g_netGame == INVALID_SOCKET || g_netRole != NetRole::Guest) return;
  NetPacket packet{};
  packet.magic = kNetMagic;
  packet.type = kNetMove;
  packet.id = g_instanceId;
  packet.hostId = g_netPeerId;
  packet.guestId = g_instanceId;
  packet.gameId = g_gameId;
  packet.moveFrom = move.from;
  packet.moveTo = move.to;
  packet.movePromo = move.promo;
  SendPacket(g_netGame, packet);
}

bool IsMyTurn() {
  return g_inGame && !g_result && !g_disconnected && g_position.blackToMove == !g_myWhite;
}

void ShowIfMyTurn() {
  if (!IsMyTurn()) return;
  if (g_window && !IsWindowVisible(g_window)) ShowChessWindow();
}

uint8_t HostGameResult() {
  if (InsufficientMaterial(g_position)) return 3;
  if (g_halfmove >= 100) return 3;
  if (g_legal.empty()) {
    if (g_inCheck) return g_position.blackToMove ? 1 : 2;
    return 3;
  }
  return 0;
}

void FinishGame(uint8_t result) {
  if (g_result) return;
  g_result = result;
  g_resultAbandon = false;
  g_selected = -1;
  g_selectedMoves.clear();
  if (g_netRole == NetRole::Host) SendState();
  ShowChessWindow();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void FinishGameAbandon() {
  if (g_result) return;
  g_result = g_myWhite ? 1 : 2;
  g_resultAbandon = true;
  g_selected = -1;
  g_selectedMoves.clear();
  ShowChessWindow();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void OnGameDisconnect() {
  CloseGameSocket();
  if (!g_inGame || g_result) return;
  if (!g_disconnected) {
    g_disconnected = true;
    g_disconnectedAt = GetTickCount64();
    UpdateTrayTip();
    if (g_window) InvalidateRect(g_window, nullptr, FALSE);
  }
}

void ApplyGuestState(const NetPacket& packet) {
  if (g_netRole != NetRole::Guest) return;
  g_position = packet.position;
  g_lastFrom = packet.lastFrom;
  g_lastTo = packet.lastTo;
  g_result = packet.result;
  g_halfmove = packet.halfmove;
  g_resultAbandon = false;
  g_disconnected = false;
  g_netPeerSeen = GetTickCount64();
  g_selected = -1;
  g_selectedMoves.clear();
  RefreshPosition();
  ShowIfMyTurn();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void StartGuestGame(const NetPacket& packet) {
  EnableGameKeepalive(g_netGame);
  SetBoardOnly(true);
  g_netRole = NetRole::Guest;
  g_myWhite = false;
  g_gameId = packet.gameId;
  g_netPeerId = packet.id;
  g_netPeerSeen = GetTickCount64();
  g_position = packet.position;
  g_lastFrom = packet.lastFrom;
  g_lastTo = packet.lastTo;
  g_result = packet.result;
  g_halfmove = packet.halfmove;
  g_resultAbandon = false;
  g_disconnected = false;
  g_selected = -1;
  g_selectedMoves.clear();
  g_inGame = true;
  g_poolFree = false;
  g_observeList = false;
  g_watching = false;
  g_watchGameId = 0;
  g_watchResult = 0;
  g_directMode = false;
  g_directPeerReady = false;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  g_screen = Screen::Game;
  if (g_window) KillTimer(g_window, kSearchTimer);
  StopLobbyDemo();
  RefreshPosition();
  ShowIfMyTurn();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void HostApplyMove(const Move& move) {
  if (!g_inGame || g_netRole != NetRole::Host) return;
  const bool pawnMove = TypeOf(g_position.board[move.from]) == kPawn;
  const bool capture = g_position.board[move.to] != 0 || move.ep;
  ApplyMove(g_position, move);
  g_lastFrom = move.from;
  g_lastTo = move.to;
  g_selected = -1;
  g_selectedMoves.clear();
  g_halfmove = (pawnMove || capture) ? 0 : g_halfmove + 1;
  RefreshPosition();
  const uint8_t result = HostGameResult();
  if (result) {
    FinishGame(result);
  } else {
    SendState();
    ShowIfMyTurn();
  }
}

void HandleGamePacket(const NetPacket& packet) {
  if (packet.type == kNetStart) {
    if (g_netRole != NetRole::None || !g_inPool || (!g_poolFree && !g_directMode)) {
      OnGameDisconnect();
      return;
    }
    if (packet.guestId && packet.guestId != g_instanceId) {
      OnGameDisconnect();
      return;
    }
    StartGuestGame(packet);
    return;
  }
  if (packet.type == kNetState && g_netRole == NetRole::Guest) {
    ApplyGuestState(packet);
    return;
  }
  if (packet.type == kNetMove && g_netRole == NetRole::Host) {
    const std::vector<Move> moves = LegalMoves(g_position);
    for (const Move& move : moves) {
      if (move.from != packet.moveFrom || move.to != packet.moveTo) continue;
      if (packet.movePromo && move.promo != packet.movePromo) continue;
      HostApplyMove(move);
      return;
    }
    SendState();
  }
}

void PollUdp() {
  if (g_netUdp == INVALID_SOCKET) return;
  for (;;) {
    NetPacket packet{};
    sockaddr_in from{};
    int fromLength = sizeof(from);
    const int received = recvfrom(g_netUdp, (char*)&packet, sizeof(packet), 0, (sockaddr*)&from,
                                  &fromLength);
    if (received == SOCKET_ERROR) break;
    if (received < (int)sizeof(NetPacket) || packet.magic != kNetMagic) continue;
    if (packet.id == 0 || packet.id == g_instanceId) continue;
    const uint64_t now = GetTickCount64();
    PeerInfo peer;
    peer.id = packet.id;
    peer.address = from;
    peer.tcpPort = packet.tcpPort;
    peer.free = packet.free != 0;
    peer.direct = packet.reserved != 0;
    peer.freeMs = packet.freeMs;
    peer.gameId = packet.gameId;
    peer.hostId = packet.hostId;
    peer.guestId = packet.guestId;
    peer.gameHostSent = packet.gameId ? packet.id : 0;
    peer.position = packet.position;
    peer.lastFrom = packet.lastFrom;
    peer.lastTo = packet.lastTo;
    peer.result = packet.result;
    peer.seen = now;
    g_peers[peer.id] = peer;

    if (g_directMode && peer.direct && !g_directPeerIp.empty()) {
      IN_ADDR expected{};
      if (InetPtonA(AF_INET, g_directPeerIp.c_str(), &expected) == 1 &&
          from.sin_addr.s_addr == expected.s_addr) {
        g_directPeerReady = true;
        g_directPeerId = peer.id;
        g_directPeerAge = peer.freeMs;
      }
    }

    if (g_watching && packet.gameId == g_watchGameId) {
      g_watchPosition = packet.position;
      g_watchLastFrom = packet.lastFrom;
      g_watchLastTo = packet.lastTo;
      g_watchResult = packet.result;
      if (g_window) InvalidateRect(g_window, nullptr, FALSE);
    }
  }
}

void PollListener() {
  if (g_netListen == INVALID_SOCKET) return;
  if (!g_directMode) {
    if (!g_inPool || !g_poolFree) return;
    if (g_netRole != NetRole::None || g_netGame != INVALID_SOCKET ||
        g_netConnecting != INVALID_SOCKET) {
      return;
    }
  } else if (g_netRole != NetRole::None || g_netGame != INVALID_SOCKET) {
    return;
  }
  sockaddr_in from{};
  int fromLength = sizeof(from);
  SOCKET accepted = accept(g_netListen, (sockaddr*)&from, &fromLength);
  if (accepted == INVALID_SOCKET) return;
  if (g_netRole != NetRole::None || g_netGame != INVALID_SOCKET) {
    closesocket(accepted);
    return;
  }
  if (!g_directMode && (!g_inPool || !g_poolFree)) {
    closesocket(accepted);
    return;
  }
  u_long nonblocking = 1;
  ioctlsocket(accepted, FIONBIO, &nonblocking);
  g_netGame = accepted;
  g_netBuffer.clear();
  g_netPeerId = 0;
  g_netPeerSeen = GetTickCount64();
}

void StartHostGame() {
  EnableGameKeepalive(g_netGame);
  SetBoardOnly(true);
  g_netPeerId = g_netConnectingId;
  g_netConnectingId = 0;
  g_netRole = NetRole::Host;
  g_myWhite = true;
  g_gameId = (uint32_t)(GetTickCount64() ^ ((uint64_t)g_instanceId * 2654435761u));
  if (!g_gameId) g_gameId = 1;
  g_result = 0;
  g_resultAbandon = false;
  g_halfmove = 0;
  g_disconnected = false;
  g_disconnectedAt = 0;
  g_position = InitialPosition();
  g_lastFrom = -1;
  g_lastTo = -1;
  g_selected = -1;
  g_selectedMoves.clear();
  g_inGame = true;
  g_poolFree = false;
  g_observeList = false;
  g_watching = false;
  g_watchGameId = 0;
  g_watchResult = 0;
  g_directMode = false;
  g_directPeerReady = false;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  g_screen = Screen::Game;
  if (g_window) KillTimer(g_window, kSearchTimer);
  StopLobbyDemo();
  SendStart();
  RefreshPosition();
  ShowChessWindow();
}

void PollConnecting() {
  if (g_netConnecting == INVALID_SOCKET) return;
  fd_set writable;
  fd_set errors;
  FD_ZERO(&writable);
  FD_ZERO(&errors);
  FD_SET(g_netConnecting, &writable);
  FD_SET(g_netConnecting, &errors);
  timeval timeout{0, 0};
  const int selected = select(0, nullptr, &writable, &errors, &timeout);
  if (selected <= 0) {
    if (GetTickCount64() - g_netConnectingSince > kConnectTimeoutMs) {
      closesocket(g_netConnecting);
      g_badPeers[g_netConnectingId] = GetTickCount64() + 5000;
      g_netConnecting = INVALID_SOCKET;
      g_netConnectingId = 0;
    }
    return;
  }
  if (FD_ISSET(g_netConnecting, &errors)) {
    closesocket(g_netConnecting);
    g_badPeers[g_netConnectingId] = GetTickCount64() + 5000;
    g_netConnecting = INVALID_SOCKET;
    g_netConnectingId = 0;
    return;
  }
  if (FD_ISSET(g_netConnecting, &writable)) {
    int error = 0;
    int length = sizeof(error);
    getsockopt(g_netConnecting, SOL_SOCKET, SO_ERROR, (char*)&error, &length);
    if (error) {
      closesocket(g_netConnecting);
      g_badPeers[g_netConnectingId] = GetTickCount64() + 5000;
      g_netConnecting = INVALID_SOCKET;
      g_netConnectingId = 0;
      return;
    }
    g_netGame = g_netConnecting;
    g_netConnecting = INVALID_SOCKET;
    g_netBuffer.clear();
    u_long nonblocking = 1;
    ioctlsocket(g_netGame, FIONBIO, &nonblocking);
    StartHostGame();
  }
}

void PollGame() {
  if (g_netGame == INVALID_SOCKET) return;
  for (;;) {
    uint8_t buffer[512];
    const int received = recv(g_netGame, (char*)buffer, sizeof(buffer), 0);
    if (received > 0) {
      g_netBuffer.insert(g_netBuffer.end(), buffer, buffer + received);
      continue;
    }
    if (received == 0) {
      OnGameDisconnect();
      return;
    }
    const int error = WSAGetLastError();
    if (error == WSAEWOULDBLOCK) break;
    OnGameDisconnect();
    return;
  }
  while (g_netBuffer.size() >= sizeof(NetPacket)) {
    NetPacket packet{};
    std::memcpy(&packet, g_netBuffer.data(), sizeof(packet));
    g_netBuffer.erase(g_netBuffer.begin(), g_netBuffer.begin() + sizeof(packet));
    if (packet.magic != kNetMagic) {
      OnGameDisconnect();
      return;
    }
    HandleGamePacket(packet);
    if (g_netGame == INVALID_SOCKET) return;
  }
}

void StartHostConnection(const PeerInfo& peer) {
  SOCKET socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (socket == INVALID_SOCKET) return;
  u_long nonblocking = 1;
  ioctlsocket(socket, FIONBIO, &nonblocking);
  sockaddr_in address = peer.address;
  address.sin_port = htons(peer.tcpPort);
  const int result = connect(socket, (const sockaddr*)&address, sizeof(address));
  if (result == SOCKET_ERROR) {
    const int error = WSAGetLastError();
    if (error != WSAEWOULDBLOCK) {
      closesocket(socket);
      g_badPeers[peer.id] = GetTickCount64() + 5000;
      return;
    }
  }
  g_netConnecting = socket;
  g_netConnectingId = peer.id;
  g_netConnectingSince = GetTickCount64();
}

void PollDirect() {
  if (!g_directMode || g_inGame || g_netRole != NetRole::None) return;
  if (!g_directPeerReady || g_directPeerId == 0) return;
  const uint64_t now = GetTickCount64();
  const auto peer = g_peers.find(g_directPeerId);
  if (peer == g_peers.end() || !peer->second.direct ||
      peer->second.seen + kPeerTimeoutMs < now) {
    g_directPeerReady = false;
    return;
  }
  if (g_netGame != INVALID_SOCKET || g_netConnecting != INVALID_SOCKET) return;
  const auto bad = g_badPeers.find(g_directPeerId);
  if (bad != g_badPeers.end() && now < bad->second) return;
  const uint64_t ownAge = now - g_directSince;
  const bool older = ownAge > g_directPeerAge ||
                     (ownAge == g_directPeerAge && g_instanceId < g_directPeerId);
  if (older) StartHostConnection(peer->second);
}

void PollPairing() {
  if (g_directMode) return;
  if (g_netRole != NetRole::None || g_netConnecting != INVALID_SOCKET ||
      g_netGame != INVALID_SOCKET) {
    return;
  }
  const uint64_t now = GetTickCount64();
  const uint64_t myWait = now - g_poolSince;
  const PeerInfo* next = nullptr;
  uint64_t nextWait = 0;
  for (const auto& entry : g_peers) {
    const PeerInfo& peer = entry.second;
    if (!peer.free || peer.direct || peer.seen + kPeerTimeoutMs < now) continue;
    const auto bad = g_badPeers.find(peer.id);
    if (bad != g_badPeers.end() && now < bad->second) continue;
    if (peer.freeMs > myWait || (peer.freeMs == myWait && peer.id < g_instanceId)) return;
    if (!next || peer.freeMs > nextWait || (peer.freeMs == nextWait && peer.id < next->id)) {
      next = &peer;
      nextWait = peer.freeMs;
    }
  }
  if (next) StartHostConnection(*next);
}

void PollNetwork() {
  if (!g_netReady) return;
  const uint64_t now = GetTickCount64();
  PollUdp();
  PollListener();
  PollConnecting();
  PollGame();

  for (auto it = g_peers.begin(); it != g_peers.end();) {
    if (it->second.seen + kPeerTimeoutMs < now) {
      it = g_peers.erase(it);
    } else {
      ++it;
    }
  }
  for (auto it = g_badPeers.begin(); it != g_badPeers.end();) {
    if (it->second < now) {
      it = g_badPeers.erase(it);
    } else {
      ++it;
    }
  }

  if (g_inGame && g_disconnected && !g_result && now - g_disconnectedAt >= kAbandonTimeoutMs) {
    FinishGameAbandon();
  }
  const int peerCount = (int)g_peers.size();
  if (peerCount != g_lastPeerCount) {
    g_lastPeerCount = peerCount;
    UpdateTrayTip();
  }
  if (g_inPool && g_poolFree && g_netRole == NetRole::None) PollPairing();
  if (g_directMode) PollDirect();
  if (g_inPool && now - g_lastBeacon >= 1000) SendBeacon();
  if (g_screen == Screen::Searching && (g_observeList || g_watching)) {
    if (g_window) InvalidateRect(g_window, nullptr, FALSE);
  }
}

void ReturnToPool() {
  CloseGameSocket();
  g_netRole = NetRole::None;
  g_inGame = false;
  g_gameId = 0;
  g_netPeerId = 0;
  g_result = 0;
  g_resultAbandon = false;
  g_disconnected = false;
  g_disconnectedAt = 0;
  g_halfmove = 0;
  g_screen = Screen::Searching;
  SetBoardOnly(false);
  g_inPool = true;
  g_poolFree = true;
  g_poolSince = GetTickCount64();
  g_directMode = false;
  g_directPeerReady = false;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  g_watchSearch = false;
  g_observeList = false;
  g_watching = false;
  g_watchGameId = 0;
  g_watchResult = 0;
  g_selected = -1;
  g_selectedMoves.clear();
  g_lastFrom = -1;
  g_lastTo = -1;
  g_inCheck = false;
  g_checkSquare = -1;
  g_searchDots = 0;
  g_caretOn = true;
  if (g_window) SetTimer(g_window, kSearchTimer, kSearchMs, nullptr);
  StartLobbyDemo();
  g_lastBeacon = 0;
  SendBeacon();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void LeavePool() {
  CloseGameSocket();
  if (g_window) KillTimer(g_window, kSearchTimer);
  g_directMode = false;
  g_directPeerReady = false;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  g_netRole = NetRole::None;
  g_inGame = false;
  g_gameId = 0;
  g_netPeerId = 0;
  g_result = 0;
  g_resultAbandon = false;
  g_disconnected = false;
  g_inPool = false;
  g_poolFree = false;
  g_observeList = false;
  g_watching = false;
  g_watchGameId = 0;
  g_watchResult = 0;
  if (g_netConnecting != INVALID_SOCKET) {
    closesocket(g_netConnecting);
    g_netConnecting = INVALID_SOCKET;
    g_netConnectingId = 0;
  }
}

void NetShutdown() {
  CloseGameSocket();
  if (g_netConnecting != INVALID_SOCKET) closesocket(g_netConnecting);
  if (g_netListen != INVALID_SOCKET) closesocket(g_netListen);
  if (g_netUdp != INVALID_SOCKET) closesocket(g_netUdp);
  g_netConnecting = INVALID_SOCKET;
  g_netListen = INVALID_SOCKET;
  g_netUdp = INVALID_SOCKET;
  if (g_netReady) WSACleanup();
  g_netReady = false;
}

void StartSearch(bool watch) {
  NetInit();
  if (g_screen == Screen::Game) return;
  if (!g_inPool) {
    g_inPool = true;
    g_poolFree = true;
    g_poolSince = GetTickCount64();
    g_lastBeacon = 0;
  }
  if (g_screen == Screen::Searching) {
    g_watchSearch = watch;
    g_observeList = watch;
    g_watching = false;
    g_directMode = false;
    g_directPeerReady = false;
    g_directPeerId = 0;
    g_directPeerAge = 0;
    if (g_inPool) g_poolFree = true;
    g_searchDots = 0;
    g_caretOn = true;
    if (g_window) SetTimer(g_window, kSearchTimer, kSearchMs, nullptr);
    UpdateTrayTip();
    if (g_window) InvalidateRect(g_window, nullptr, FALSE);
    return;
  }
  g_watchSearch = watch;
  g_observeList = watch;
  g_watching = false;
  g_directMode = false;
  g_directPeerReady = false;
  g_directPeerId = 0;
  g_directPeerAge = 0;
  if (g_inPool) g_poolFree = true;
  g_screen = Screen::Searching;
  g_blink = false;
  g_selected = -1;
  g_selectedMoves.clear();
  g_lastFrom = -1;
  g_lastTo = -1;
  g_inCheck = false;
  g_checkSquare = -1;
  g_searchDots = 0;
  g_caretOn = true;
  if (g_window) SetTimer(g_window, kSearchTimer, kSearchMs, nullptr);
  StartLobbyDemo();
  SendBeacon();
  UpdateTrayTip();
  if (g_window) InvalidateRect(g_window, nullptr, FALSE);
}

void GoToLobby() {
  LeavePool();
  if (g_window) KillTimer(g_window, kBlinkTimer);
  g_blink = false;
  g_watchSearch = false;
  g_screen = Screen::Lobby;
  SetBoardOnly(false);
  ResetGame();
  StartLobbyDemo();
}

void PlayMove(const Move& move) {
  if (g_inGame && g_netRole == NetRole::Guest) {
    SendMove(move);
    g_selected = -1;
    g_selectedMoves.clear();
    if (g_window) InvalidateRect(g_window, nullptr, FALSE);
    return;
  }
  if (g_inGame && g_netRole == NetRole::Host) {
    HostApplyMove(move);
    return;
  }
  ApplyMove(g_position, move);
  g_lastFrom = move.from;
  g_lastTo = move.to;
  g_selected = -1;
  g_selectedMoves.clear();
  RefreshPosition();
}

void BoardClick(int row, int column) {
  if (g_inGame && !IsMyTurn()) return;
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
  AppendMenuW(menu, MF_STRING, kMenuNew, L"Volver al inicio");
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

void ShowOptionsMenu() {
  HMENU menu = CreatePopupMenu();
  if (!menu) return;
  AppendMenuW(menu, MF_STRING | (g_pinned ? MF_CHECKED : 0), kMenuPin, L"Siempre encima");
  AppendMenuW(menu, MF_STRING, kMenuSave, L"Guardar posición");

  POINT point{};
  GetCursorPos(&point);
  SetForegroundWindow(g_window);
  TrackPopupMenu(menu, TPM_LEFTBUTTON, point.x, point.y, 0, g_window, nullptr);
  DestroyMenu(menu);
}

void ActivateMenuItem(int index) {
  switch (index) {
    case 0:
      StartSearch(false);
      break;
    case 1:
      StartSearch(true);
      break;
    case 2:
      ShowOptionsMenu();
      break;
    case 3:
      if (g_window) DestroyWindow(g_window);
      break;
    default:
      break;
  }
}

int MenuIndexAt(int x, int y) {
  if (x < kMenuNicheX || x >= kMenuNicheX + kMenuNiche) return -1;
  for (int index = 0; index < kMenuItems; ++index) {
    const int top = kMenuNicheTop + index * kMenuNicheStride;
    if (y >= top && y < top + kMenuNiche) return index;
  }
  return -1;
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
      if (point.x < kBorder || point.y < kBorder || point.y >= client.bottom - kBorder) {
        return HTCAPTION;
      }
      return HTCLIENT;
    }

    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        POINT point{};
        GetCursorPos(&point);
        ScreenToClient(window, &point);
        const bool menu = MenuIndexAt(point.x, point.y) >= 0;
        const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        SetCursor(LoadCursorW(nullptr, alt ? IDC_SIZEALL : (menu ? IDC_HAND : IDC_ARROW)));
        return TRUE;
      }
      break;

    case WM_MOUSEMOVE: {
      const int hover = MenuIndexAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
      if (hover != g_menuHover) {
        g_menuHover = hover;
        InvalidateRect(window, nullptr, FALSE);
      }
      TRACKMOUSEEVENT track{};
      track.cbSize = sizeof(track);
      track.dwFlags = TME_LEAVE;
      track.hwndTrack = window;
      TrackMouseEvent(&track);
      break;
    }

    case WM_MOUSELEAVE:
      if (g_menuHover != -1) {
        g_menuHover = -1;
        InvalidateRect(window, nullptr, FALSE);
      }
      return 0;

    case WM_LBUTTONDOWN: {
      const int x = GET_X_LPARAM(lparam);
      const int y = GET_Y_LPARAM(lparam);
      g_menuPressed = MenuIndexAt(x, y);
      if (g_menuPressed >= 0) return 0;
      if (g_screen == Screen::Game && g_result) {
        ReturnToPool();
        return 0;
      }
      if (g_screen == Screen::Game && x >= kBorder && y >= kBorder && x < kBorder + kBoard &&
          y < kBorder + kBoard) {
        int row = (y - kBorder) / kCell;
        int column = (x - kBorder) / kCell;
        if (!g_myWhite) {
          row = 7 - row;
          column = 7 - column;
        }
        BoardClick(row, column);
        return 0;
      }
      if (g_screen == Screen::Searching && g_watching && g_watchResult) {
        g_watching = false;
        g_observeList = true;
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      if (g_screen == Screen::Searching && g_observeList) {
        uint32_t gameId = 0;
        if (ObserveRowAt(x, y, gameId) >= 0) WatchGame(gameId);
        return 0;
      }
      return 0;
    }

    case WM_LBUTTONUP: {
      const int x = GET_X_LPARAM(lparam);
      const int y = GET_Y_LPARAM(lparam);
      const int pressed = g_menuPressed;
      g_menuPressed = -1;
      if (pressed >= 0 && MenuIndexAt(x, y) == pressed) ActivateMenuItem(pressed);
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

    case WM_KEYDOWN:
      if (wparam == VK_RETURN && g_screen == Screen::Lobby) {
        StartSearch(false);
        return 0;
      }
      if (g_screen == Screen::Searching && !g_observeList && !g_watching && !g_directMode) {
        if (wparam == VK_TAB) {
          IpMoveField((GetKeyState(VK_SHIFT) & 0x8000) != 0 ? -1 : 1, true);
          return 0;
        }
        if (wparam == VK_LEFT || wparam == VK_UP) {
          IpMoveField(-1, false);
          return 0;
        }
        if (wparam == VK_RIGHT || wparam == VK_DOWN) {
          IpMoveField(1, false);
          return 0;
        }
        if (wparam == VK_BACK) {
          IpBackspace();
          return 0;
        }
        if (wparam == VK_RETURN) {
          TryDirectConnect();
          return 0;
        }
      }
      if (wparam == VK_ESCAPE && g_screen == Screen::Searching) {
        GoToLobby();
        return 0;
      }
      break;

    case WM_CHAR:
      if (wparam == L'\r' || wparam == L'\n') return 0;
      if (g_screen == Screen::Searching && !g_observeList && !g_watching && !g_directMode) {
        if (wparam >= L'0' && wparam <= L'9') {
          IpAppendDigit((char)wparam);
          return 0;
        }
        if (wparam == L'.') {
          IpAppendDot();
          return 0;
        }
      }
      break;

    case WM_TIMER:
      if (wparam == kBlinkTimer && g_screen == Screen::Searching) {
        g_blink = !g_blink;
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      if (wparam == kLobbyTimer && (g_screen == Screen::Lobby || g_screen == Screen::Searching)) {
        TickLobbyDemo();
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      if (wparam == kNetTimer) {
        PollNetwork();
        return 0;
      }
      if (wparam == kSearchTimer && g_screen == Screen::Searching) {
        g_searchDots = (g_searchDots + 1) & 3;
        g_caretOn = !g_caretOn;
        InvalidateRect(window, nullptr, FALSE);
        return 0;
      }
      break;

    case WM_DPICHANGED: {
      const RECT* suggested = (const RECT*)lparam;
      SetWindowPos(window, nullptr, suggested->left, suggested->top, g_windowWidth, kWindowHeight,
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
          GoToLobby();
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
      KillTimer(window, kBlinkTimer);
      KillTimer(window, kLobbyTimer);
      KillTimer(window, kNetTimer);
      KillTimer(window, kSearchTimer);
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

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
  g_instance = instance;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

  g_multiInstance = commandLine && wcsstr(commandLine, L"--multi") != nullptr;
  g_tcpPort = g_multiInstance ? (uint16_t)(kGamePort + 1 + (GetCurrentProcessId() % 100))
                              : kGamePort;

  if (!g_multiInstance) {
    HANDLE single = CreateMutexW(nullptr, FALSE, kInstanceMutex);
    if (single && GetLastError() == ERROR_ALREADY_EXISTS) {
      if (HWND running = FindWindowW(kWindowClass, nullptr)) {
        PostMessageW(running, kCommandShow, 0, 0);
      }
      return 0;
    }
  }

  wchar_t settings[MAX_PATH] = {};
  GetModuleFileNameW(instance, settings, MAX_PATH);
  PathRemoveFileSpecW(settings);
  PathAppendW(settings, kSettingsFile);
  g_settingsPath = settings;

  LoadOptions();

  if (!LoadArt()) {
    MessageBoxW(nullptr,
                L"No pude leer el arte incrustado. Revisá que los 12 PNG de assets\\pieces "
                L"midan 16×16 y los 4 de assets\\menu midan 16×16, todos con fondo transparente.",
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
  int x = work.right - kWindowWidth - kMargin;
  int y = work.bottom - kWindowHeight - kMargin;
  if (g_hasSavedPosition) {
    x = g_savedX;
    y = g_savedY;
  }
  RECT place{x, y, x + kWindowWidth, y + kWindowHeight};
  if (!MonitorFromRect(&place, MONITOR_DEFAULTTONULL)) {
    x = work.right - kWindowWidth - kMargin;
    y = work.bottom - kWindowHeight - kMargin;
  }

  const LONG exStyle = g_pinned ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW;
  g_window = CreateWindowExW(exStyle, kWindowClass, kTitle, WS_POPUP, x, y, kWindowWidth,
                             kWindowHeight, nullptr, nullptr, instance, nullptr);
  if (!g_window) return 1;

  SetWindowPos(g_window, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

  g_iconSmall = MakeIcon(16);
  g_iconBig = MakeIcon(32);
  SendMessageW(g_window, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
  SendMessageW(g_window, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);

  ShowWindow(g_window, SW_SHOW);
  ApplyPinned();
  SetForegroundWindow(g_window);
  SetFocus(g_window);
  Present(g_window);
  RegisterHotKey(g_window, kHotkeyToggle, MOD_CONTROL | MOD_ALT, 'C');
  AddTrayIcon();
  SetTimer(g_window, kNetTimer, kNetMs, nullptr);
  RefreshPosition();
  StartLobbyDemo();

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  NetShutdown();
  if (g_iconSmall) DestroyIcon(g_iconSmall);
  if (g_iconBig) DestroyIcon(g_iconBig);
  if (g_wic) g_wic->Release();
  CoUninitialize();
  return 0;
}
