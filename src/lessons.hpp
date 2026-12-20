#pragma once
// Tutorial content. `solution` is a space-separated list of moves used by the automated test.
enum Goal { READ, CAPTURE_ALL, ANY_MOVE, MATE, CASTLE, PROMOTE, EN_PASSANT };
struct Lesson { const char *title, *text, *task, *fen, *hero; Goal goal; const char* solution; bool remorse = false; const char* guilty = ""; };
static const Lesson LESSONS[] = {
    {"THE BASICS", "Two armies, ivory and purple. Ivory counts as White and always moves first. Then you take turns, one move each.\nLand on an enemy piece to capture it. Trap the enemy king to win!",
     "Press NEXT to meet the pieces.", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "", READ, ""},
    {"PAWN", "Pawns walk straight ahead, one square at a time. On its very first move a pawn may go two.\nPawns capture differently: one square diagonally forward.",
     "Capture both pawns.", "8/8/4p3/3p4/8/8/4P3/8 w - - 0 1", "e2", CAPTURE_ALL, "e4 exd5 dxe6"},
    {"ROOK", "The rook slides in straight lines: forward, back, left or right, as far as it likes.\nIt can't pass through other pieces.",
     "Capture all 3 pawns.", "8/8/p4p2/8/8/8/5p2/R7 w - - 0 1", "a1", CAPTURE_ALL, "Rxa6 Rxf6 Rxf2"},
    {"BISHOP", "The bishop slides diagonally, as far as it likes.\nSo each bishop stays on the same square colour for the whole game.",
     "Capture all 3 pawns.", "3p4/8/8/p5p1/8/8/8/2B5 w - - 0 1", "c1", CAPTURE_ALL, "Bxg5 Bxd8 Bxa5"},
    {"QUEEN", "The queen is the strongest piece. She moves like a rook and a bishop combined: any direction, any distance.",
     "Capture all 3 pawns.", "6p1/8/8/3p4/8/6p1/8/3Q4 w - - 0 1", "d1", CAPTURE_ALL, "Qxd5 Qxg8 Qxg3"},
    {"KNIGHT", "The knight moves in an L shape: two squares one way, then one to the side.\nIt is the only piece that can jump over others.",
     "Capture all 3 pawns.", "8/8/5p2/3p4/8/2p5/PP1P4/1N6 w - - 0 1", "b1", CAPTURE_ALL, "Nxc3 Nxd5 Nxf6"},
    {"KING", "The king moves one square in any direction.\nHe is the piece you must protect, so he can never step onto a square an enemy attacks.",
     "Capture both pawns.", "8/8/8/3p4/8/4p3/8/4K3 w - - 0 1", "e1", CAPTURE_ALL, "Ke2 Kxe3 Kd4 Kxd5"},
    {"CHECK", "A king under attack is in CHECK, and you must fix it at once:\n- move the king away\n- block the attack\n- capture the attacker",
     "Get out of check, any way you like.", "4r2k/8/8/8/B7/8/8/4K1N1 w - - 0 1", "", ANY_MOVE, "Bxe8"},
    {"CHECKMATE", "If a king is in check and nothing can save him, that is CHECKMATE and the game is over.\nHere the enemy king is boxed in by his own pawns.",
     "Checkmate in one move!", "6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1", "a1", MATE, "Ra8#"},
    {"STALEMATE", "It is Black's turn. The king is NOT in check, but has no legal move. That is STALEMATE: a draw.\nIf you are winning, don't let it happen! Repeating a position 3 times is also a draw.",
     "Look closely, then press NEXT.", "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", "", READ, ""},
    {"CASTLING", "Once per game the king can move two squares toward a rook, which hops over him.\nOnly if neither has moved, the path is clear, and the king isn't in, passing through or entering check.",
     "Move the king two squares right.", "4k3/8/8/8/8/8/5PPP/4K2R w K - 0 1", "e1", CASTLE, "O-O"},
    {"PROMOTION", "A pawn that reaches the far end of the board turns into a queen, rook, bishop or knight.\nThe queen is nearly always best.",
     "Walk the pawn to the end.", "8/8/1P6/8/8/8/8/8 w - - 0 1", "b6", PROMOTE, "b7 b8=Q"},
    {"EN PASSANT", "The odd one! If an enemy pawn moves two squares and lands beside your pawn, you may capture it as if it had moved only one.\nYou must do it on your very next turn.",
     "Purple just moved two squares. Take it diagonally!", "8/8/8/3pP3/8/8/8/8 w - d6 0 1", "e5", EN_PASSANT, "exd6"},
    {"REMORSE CHESS", "A special mode with one twist: capturing makes a piece feel GUILTY.\nA guilty piece (blue ring, tears) can still move and block, but it can't capture or give check.",
     "Take the pawn and see.", "8/8/8/8/3p4/8/8/3R4 w - - 0 1", "d1", CAPTURE_ALL, "Rxd4", true},
    {"FORGIVENESS", "Only bishops can forgive. Move a bishop next to guilty friends and all of them can capture again.\nThe bishop has to move there itself. Lose both bishops and guilt stays!",
     "Forgive the rook, then take the pawn.", "8/3p4/8/8/3R4/8/6B1/8 w - - 0 1", "g2", CAPTURE_ALL, "Be4 Rxd7", true, "d4"},
    {"READY TO PLAY", "What pieces are worth:\nPawn 1, Knight 3, Bishop 3, Rook 5, Queen 9.\nTips: fight for the centre, bring out knights and bishops early, and castle soon.",
     "Try a game on EASY!", "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 1", "", READ, ""},
};
static const int NLESSONS = sizeof LESSONS / sizeof *LESSONS, REMORSE_LESSON = 13;
