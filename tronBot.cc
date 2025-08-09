#include <bits/stdc++.h>
using namespace std;

//  constants
const int INF_DIST = 1000000;
const int MAX_PLAYERS = 4;
const int SEARCH_DEPTH = 6;

//  structs
struct gridNode {
    int x = -1;
    int y = -1;
    int step = 0;
    int playerId = -1;
    int dir = -1;

    gridNode() = default;
    gridNode(int x_, int y_) : x{x_}, y{y_}, step{0}, playerId{-1}, dir{-1} {}
    gridNode(int x_, int y_, int step_, int playerId_, int dir_)
        : x{x_}, y{y_}, step{step_}, playerId{playerId_}, dir{dir_} {}
};

struct gameState {
    int grid[20][30];
    int activePlayers[MAX_PLAYERS];
    int playerDirection[MAX_PLAYERS];
    int numOfPlayers = 0;
    int myPlayer = 0;
    int currentPlayer = 0;
    gridNode playerHeads[MAX_PLAYERS];

    gameState() {
        for (int y = 0; y < 20; ++y)
            for (int x = 0; x < 30; ++x)
                grid[y][x] = -1;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            activePlayers[i] = 0;
            playerDirection[i] = -1;
            playerHeads[i] = gridNode(-1, -1);
        }
    }
};

gameState gs; // global current state (keeps being updated by main loop)

// helpers
int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
string dirNames[4] = {"UP", "RIGHT", "DOWN", "LEFT"};

// returns true if dir1 and dir2 are opposite
bool oppDir(int dir1, int dir2) {
    if (dir1 == -1 || dir2 == -1) return false;
    return ((dir1 + 2) % 4) == dir2;
}

// return next active player index after cur (or -1 if none)
int next_active_player(const gameState &s, int cur) {
    if (s.numOfPlayers <= 0) return -1;
    int p = cur;
    for (int i = 0; i < gs.numOfPlayers; ++i) {
        p = (p + 1) % gs.numOfPlayers;
        if (s.activePlayers[p]) return p;
    }
    return -1;
}

// Multi-source BFS on a given state: compute fav squares for given myPlayer
int evaluate_state_voronoi(const gameState &s, int myPlayerId) {
    bool fav[20][30] = {};
    int tempGrid[20][30];
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 30; ++x)
            tempGrid[y][x] = INF_DIST;

    queue<gridNode> q;
    // push all active heads
    for (int p = 0; p < s.numOfPlayers; ++p) {
        if (!s.activePlayers[p]) continue;
        const gridNode &h = s.playerHeads[p];
        if (h.x == -1 || h.y == -1) continue;
        tempGrid[h.y][h.x] = 0;
        q.push(gridNode(h.x, h.y, 0, p, s.playerDirection[p]));
    }

    while (!q.empty()) {
        gridNode it = q.front(); q.pop();
        for (int d = 0; d < 4; ++d) {
            if (oppDir(it.dir, d)) continue;
            int nx = it.x + dx[d], ny = it.y + dy[d];
            if (nx < 0 || nx >= 30 || ny < 0 || ny >= 20) continue;
            if (s.grid[ny][nx] != -1) continue;
            if (tempGrid[ny][nx] > it.step + 1) {
                tempGrid[ny][nx] = it.step + 1;
                if (it.playerId == myPlayerId) fav[ny][nx] = true;
                q.push(gridNode(nx, ny, it.step + 1, it.playerId, d));
            }
        }
    }

    // compute counts
    int myCount = 0;
    int freeCells = 0;
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 30; ++x) {
            if (s.grid[y][x] != -1) continue;
            ++freeCells;
            if (fav[y][x]) ++myCount;
        }
    }

    // utility: myCount minus (others' share)
    int oppShare = (freeCells - myCount);
    int denom = max(1, (s.numOfPlayers - 1));
    int utility = myCount - (oppShare / denom);
    return utility;
}

// Generate legal moves (directions) for player in state s
vector<int> legal_moves(const gameState &s, int player) {
    vector<int> moves;
    if (!s.activePlayers[player]) return moves;
    const gridNode &h = s.playerHeads[player];
    if (h.x == -1 || h.y == -1) return moves;
    for (int d = 0; d < 4; ++d) {
        if (oppDir(s.playerDirection[player], d)) continue; // cant reverse
        int nx = h.x + dx[d], ny = h.y + dy[d];
        if (nx < 0 || nx >= 30 || ny < 0 || ny >= 20) continue;
        if (s.grid[ny][nx] != -1) continue;
        moves.push_back(d);
    }
    return moves;
}

// Simulate a move for 'player' in direction 'd', return new state and set new currentPlayer
gameState simulate_move(const gameState &s, int player, int d) {
    gameState ns = s;
    gridNode &h = ns.playerHeads[player];
    int nx = h.x + dx[d], ny = h.y + dy[d];
    // mark new cell occupied by player
    ns.grid[ny][nx] = player;
    // update head and direction
    ns.playerHeads[player] = gridNode(nx, ny);
    ns.playerDirection[player] = d;
    // find next active player (starting after current player)
    int next = player;
    int found = 0;
    for (int i = 0; i < gs.numOfPlayers; i++) {
        next = (next + 1) % gs.numOfPlayers;
        if (ns.activePlayers[next]) { found = 1; break; }
    }
    ns.currentPlayer = found ? next : -1;
    return ns;
}

// Alpha-Beta (paranoid): maximize for myPlayer, minimize for others
int alpha_beta(const gameState &s, int depth, int alpha, int beta, int myPlayerId) {
    // terminal checks
    if (depth == 0) return evaluate_state_voronoi(s, myPlayerId);
    if (!s.activePlayers[myPlayerId]) return -INF_DIST; // dead -> terrible score

    int cur = s.currentPlayer;
    if (cur == -1) return evaluate_state_voronoi(s, myPlayerId);

    // generate moves
    vector<int> moves = legal_moves(s, cur);
    if (moves.empty()) {
        gameState ns = s;
        ns.activePlayers[cur] = 0;
        ns.playerHeads[cur] = gridNode(-1, -1);
        int next = next_active_player(ns, cur);
        ns.currentPlayer = next;
        return alpha_beta(ns, depth - 1, alpha, beta, myPlayerId);
    }

    if (cur == myPlayerId) {
        int value = -INF_DIST;
        for (int mv : moves) {
            gameState child = simulate_move(s, cur, mv);
            int score = alpha_beta(child, depth - 1, alpha, beta, myPlayerId);
            value = max(value, score);
            alpha = max(alpha, value);
            if (alpha >= beta) break;
        }
        return value;
    } else {
        int value = INF_DIST;
        for (int mv : moves) {
            gameState child = simulate_move(s, cur, mv);
            int score = alpha_beta(child, depth - 1, alpha, beta, myPlayerId);
            value = min(value, score);
            beta = min(beta, value);
            if (alpha >= beta) break;
        }
        return value;
    }
}

// Top-level chooser: returns best move direction for gs.myPlayer
int choose_move_with_ab(const gameState &currentState, int searchDepth) {
    gameState start = currentState;
    start.currentPlayer = currentState.myPlayer;

    vector<int> moves = legal_moves(start, start.myPlayer);
    if (moves.empty()) return -1;

    int bestMove = moves[0];
    int bestScore = -INF_DIST;

    for (int mv : moves) {
        gameState child = simulate_move(start, start.myPlayer, mv);
        int score = alpha_beta(child, searchDepth - 1, -INF_DIST, INF_DIST, start.myPlayer);
        if (score > bestScore) {
            bestScore = score;
            bestMove = mv;
        }
    }
    return bestMove;
}

// get direction from two coordinates
int getDirection(int x0, int y0, int x1, int y1) {
    if (x1 != x0) return (x1 - x0 > 0) ? 1 : 3;
    return (y1 - y0 > 0) ? 2 : 0;
}

int nextMove() {
    // build a copy of current globals into a gameState
    gameState cur;
    // copy grid & meta
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 30; ++x)
            cur.grid[y][x] = gs.grid[y][x];
    for (int i = 0; i < gs.numOfPlayers; ++i) {
        cur.activePlayers[i] = gs.activePlayers[i];
        cur.playerDirection[i] = gs.playerDirection[i];
        cur.playerHeads[i] = gs.playerHeads[i];
    }
    cur.numOfPlayers = gs.numOfPlayers;
    cur.myPlayer = gs.myPlayer;
    cur.currentPlayer = gs.myPlayer;

    int mv = choose_move_with_ab(cur, SEARCH_DEPTH);
    if (mv == -1) {
        // fallback: choose any legal move
        vector<int> moves = legal_moves(cur, cur.myPlayer);
        if (!moves.empty()) mv = moves[0];
        else mv = 0;
    }
    // update global playerDirection (so game remembers last move)
    gs.playerDirection[gs.myPlayer] = mv;
    return mv;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // init global grid to -1
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 30; ++x)
            gs.grid[y][x] = -1;

    while (1) {
        cin >> gs.numOfPlayers >> gs.myPlayer;
        cin.ignore();

        for (int i = 0; i < MAX_PLAYERS; ++i) {
            if (i < gs.numOfPlayers) {
            } else {
                gs.activePlayers[i] = 0;
                gs.playerHeads[i] = gridNode(-1, -1);
                gs.playerDirection[i] = -1;
            }
        }

        for (int player = 0; player < gs.numOfPlayers; player++) {
            int x0, y0, x1, y1;
            cin >> x0 >> y0 >> x1 >> y1;
            cin.ignore();

            if (x0 == -1) {
                if (gs.activePlayers[player]) {
                    // remove player cells
                    for (int y = 0; y < 20; ++y)
                        for (int x = 0; x < 30; ++x)
                            if (gs.grid[y][x] == player) gs.grid[y][x] = -1;
                }
                gs.activePlayers[player] = 0;
                gs.playerHeads[player] = gridNode(-1, -1);
                gs.playerDirection[player] = -1;
            } else {
                // update head cell (grid[y][x])
                gs.grid[y1][x1] = player;
                gs.activePlayers[player] = 1;
                auto prevLoc = gs.playerHeads[player];
                if (prevLoc.x != -1 && prevLoc.y != -1) {
                    gs.playerDirection[player] = getDirection(prevLoc.x, prevLoc.y, x1, y1);
                }
                gs.playerHeads[player] = gridNode(x1, y1);
            }
        }

        int moveDir = nextMove();
        string move = dirNames[moveDir];
        cout << move << endl;
    }

    return 0;
}
