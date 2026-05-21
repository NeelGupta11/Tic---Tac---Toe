#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")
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
    for (int i=0;i<9;i++)
        if (board[i] != 'X' && board[i] != 'O') return false;
    return true;
}

// ---------- Game Thread ----------
void handleGame(SOCKET player1, SOCKET player2, int gameID) {
    char board[9] = {'1','2','3','4','5','6','7','8','9'};
    char turn = 'X';
    int move;
    char status = 'C';

    {
        lock_guard<mutex> lock(coutMutex);
        cout << "\n[Game " << gameID << "] Started!\n";
    }

    // Send symbols
    string symbol1="{\"data\":\"X\",\"datatype\":\"symbol\"}";
    send(player1, symbol1.c_str(), symbol1.length(), 0);
    string symbol2="{\"data\":\"O\",\"datatype\":\"symbol\"}";
    send(player2, symbol2.c_str(), symbol2.length(), 0);
    Sleep(50);

    while (true) {
        SOCKET current  = (turn == 'X') ? player1 : player2;
        SOCKET opponent = (turn == 'X') ? player2 : player1;

        // 11-byte packet: 9 board + turn + status
        char msg[11];
        memcpy(msg, board, 9);
        msg[9] = turn;
        msg[10] = status;
        string boardStr(msg, 11);
        string msg2 = "{\"data\":\"" + boardStr + "\",\"datatype\":\"board\"}";
        send(player1,msg2.c_str(),msg2.length(), 0);
        send(player2,msg2.c_str(),msg2.length(), 0);

        if (status == 'W' || status == 'D') break;

        int bytes = recv(current, (char*)&move, sizeof(move), 0);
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

    closesocket(player1);
    closesocket(player2);

    {
        lock_guard<mutex> lock(coutMutex);
        cout << "[Game " << gameID << "] Game Over.\n";
    }
}

// ---------- MAIN SERVER ----------
int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(serverSocket, SOMAXCONN);

    cout << "Server running on port 8080.\n";

    vector<thread> gameThreads;
    vector<SOCKET> waitingPlayers;                // Random
    vector<pair<SOCKET, string>> waitingRooms;    // Custom rooms

    int gameID = 1;
    int roomCounter = 1;

    while (true) {
        SOCKET client = accept(serverSocket, NULL, NULL);
        if (client == INVALID_SOCKET) continue;

        {
            lock_guard<mutex> lock(coutMutex);
            cout << "New player connected.\n";
        }

        // Send menu
        // string menu = "1 = Random Match\n2 = Create Room\n3 = Join Room\n";
        // send(client, menu.c_str(), menu.size() + 1, 0);

        int option;
        int bytes = recv(client, (char*)&option, sizeof(option), 0);
        if (bytes <= 0) { closesocket(client); continue; }
        cout<<option<<endl;
        // cout<<"hello"<<endl;
        // ----------- RANDOM MATCH -----------
        if (option == 1) {
            waitingPlayers.push_back(client);

            if (waitingPlayers.size() >= 2) {
                SOCKET p1 = waitingPlayers[0];
                SOCKET p2 = waitingPlayers[1];

                waitingPlayers.erase(waitingPlayers.begin());
                waitingPlayers.erase(waitingPlayers.begin());

                gameThreads.emplace_back(handleGame, p1, p2, gameID++);
            }
        }

        // ----------- CREATE ROOM -----------
        else if (option == 2) {
            string roomID = to_string(roomCounter++);
            waitingRooms.push_back({client, roomID});
            string msg = "{\"data\":" + roomID + ",\"datatype\":\"roomID\"}";
            send(client, msg.c_str(), msg.size() , 0);

            {
                lock_guard<mutex> lock(coutMutex);
                cout << "Created Room ID: " << roomID << endl;
            }
        }

        // ----------- JOIN ROOM -----------
        else if (option == 3) {
            int buffer;
            // cout<<"ehy"<<endl;
            int bytes = recv(client, (char*)&buffer, sizeof(buffer), 0);
            if (bytes <= 0) {
                closesocket(client);
                continue;
            }
            cout<<buffer<<endl;
            // cout<<buffer<<endl;
            // buffer[bytes] = '\0';
            string joinID=to_string(buffer);

            bool found = false;

            for (int i = 0; i < waitingRooms.size(); i++) {
                if (waitingRooms[i].second == joinID) {
                    SOCKET p1 = waitingRooms[i].first;

                    waitingRooms.erase(waitingRooms.begin() + i);

                    gameThreads.emplace_back(handleGame, p1, client, gameID++);
                    found = true;
                    break;
                }
            }

            if (!found) {
                string msg = "Room Not Found";
                send(client, msg.c_str(), msg.size() + 1, 0);
            }
        }
    }

    for (auto &t : gameThreads) t.join();

    closesocket(serverSocket);
    WSACleanup();
    return 0;
}
