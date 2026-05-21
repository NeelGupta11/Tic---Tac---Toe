#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <cstring>
using namespace std;

mutex coutMutex;

// ---------- Tic Tac Toe Helpers ----------
void printBoard(char board[]) {
    lock_guard<mutex> lock(coutMutex);
    cout << "\nCurrent board:\n";
    for (int i = 0; i < 9; i++) {
        cout << board[i] << " ";
        if ((i + 1) % 3 == 0) cout << endl;
    }
}

bool checkWin(char board[]) {
    int winCombo[8][3] = {
        {0,1,2}, {3,4,5}, {6,7,8},
        {0,3,6}, {1,4,7}, {2,5,8},
        {0,4,8}, {2,4,6}
    };
    for (auto &c : winCombo)
        if (board[c[0]] == board[c[1]] && board[c[1]] == board[c[2]])
            return true;
    return false;
}

bool isFull(char board[]) {
    for (int i = 0; i < 9; i++)
        if (board[i] != 'X' && board[i] != 'O') return false;
    return true;
}

// ---------- Game Thread ----------
void handleGame(int player1, int player2, int gameID) {
    char board[9] = {'1','2','3','4','5','6','7','8','9'};
    char turn = 'X';
    char status = 'C';
    int move;

    {
        lock_guard<mutex> lock(coutMutex);
        cout << "\n[Game " << gameID << "] Started!\n";
    }

    // Send symbols
    string symbol1 = "{\"data\":\"X\",\"datatype\":\"symbol\"}";
    send(player1, symbol1.c_str(), symbol1.length(), 0);

    string symbol2 = "{\"data\":\"O\",\"datatype\":\"symbol\"}";
    send(player2, symbol2.c_str(), symbol2.length(), 0);

    usleep(50000);

    while (true) {
        int current  = (turn == 'X') ? player1 : player2;
        int opponent = (turn == 'X') ? player2 : player1;

        char msg[11];
        memcpy(msg, board, 9);
        msg[9] = turn;
        msg[10] = status;

        string boardStr(msg, 11);
        string msg2 = "{\"data\":\"" + boardStr + "\",\"datatype\":\"board\"}";

        send(player1, msg2.c_str(), msg2.length(), 0);
        send(player2, msg2.c_str(), msg2.length(), 0);

        if (status == 'W' || status == 'D') break;

        int bytes = recv(current, &move, sizeof(move), 0);
        if (bytes <= 0) {
            lock_guard<mutex> lock(coutMutex);
            cout << "[Game " << gameID << "] Player disconnected.\n";
            break;
        }

        if (move < 1 || move > 9 || board[move - 1] == 'X' || board[move - 1] == 'O')
            continue;

        board[move - 1] = turn;

        if (checkWin(board)) status = 'W';
        else if (isFull(board)) status = 'D';
        else turn = (turn == 'X') ? 'O' : 'X';
    }

    close(player1);
    close(player2);

    {
        lock_guard<mutex> lock(coutMutex);
        cout << "[Game " << gameID << "] Game Over.\n";
    }
}

// ---------- MAIN SERVER ----------
int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(serverSocket, SOMAXCONN);

    cout << "C++ Server running on port 8080\n";

    vector<thread> gameThreads;
    vector<int> waitingPlayers;
    vector<pair<int, string>> waitingRooms;

    int gameID = 1;
    int roomCounter = 1;

    while (true) {
        int client = accept(serverSocket, NULL, NULL);
        if (client < 0) continue;

        cout << "New player connected.\n";

        int option;
        int bytes = recv(client, &option, sizeof(option), 0);
        if (bytes <= 0) { close(client); continue; }

        cout << option << "\n";

        if (option == 1) {
            waitingPlayers.push_back(client);

            if (waitingPlayers.size() >= 2) {
                int p1 = waitingPlayers[0];
                int p2 = waitingPlayers[1];

                waitingPlayers.erase(waitingPlayers.begin());
                waitingPlayers.erase(waitingPlayers.begin());

                gameThreads.emplace_back(handleGame, p1, p2, gameID++);
            }
        }
        else if (option == 2) {
            string roomID = to_string(roomCounter++);
            waitingRooms.push_back({client, roomID});

            string msg = "{\"data\":" + roomID + ",\"datatype\":\"roomID\"}";
            send(client, msg.c_str(), msg.length(), 0);

            cout << "Created Room ID: " << roomID << endl;
        }
        else if (option == 3) {
            int roomNum;
            int bytes = recv(client, &roomNum, sizeof(roomNum), 0);
            if (bytes <= 0) { close(client); continue; }

            string joinID = to_string(roomNum);
            bool found = false;

            for (int i = 0; i < waitingRooms.size(); i++) {
                if (waitingRooms[i].second == joinID) {
                    int p1 = waitingRooms[i].first;

                    waitingRooms.erase(waitingRooms.begin() + i);

                    gameThreads.emplace_back(handleGame, p1, client, gameID++);
                    found = true;
                    break;
                }
            }

            if (!found) {
                string msg = "Room Not Found";
                send(client, msg.c_str(), msg.length(), 0);
            }
        }
    }

    close(serverSocket);
    return 0;
}
