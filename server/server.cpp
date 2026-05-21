#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstdlib>

using namespace std;

mutex coutMutex;

// ---------- Tic Tac Toe Helpers ----------
void printBoard(char board[]) {
    lock_guard<mutex> lock(coutMutex);

    cout << "\nCurrent board:\n";

    for (int i = 0; i < 9; i++) {
        cout << board[i] << " ";

        if ((i + 1) % 3 == 0)
            cout << endl;
    }
}

bool checkWin(char board[]) {
    int winCombo[8][3] = {
        {0,1,2},
        {3,4,5},
        {6,7,8},
        {0,3,6},
        {1,4,7},
        {2,5,8},
        {0,4,8},
        {2,4,6}
    };

    for (auto &c : winCombo) {
        if (
            board[c[0]] == board[c[1]] &&
            board[c[1]] == board[c[2]]
        ) {
            return true;
        }
    }

    return false;
}

bool isFull(char board[]) {
    for (int i = 0; i < 9; i++) {
        if (board[i] != 'X' && board[i] != 'O')
            return false;
    }

    return true;
}

// ---------- Game Thread ----------
void handleGame(int player1, int player2, int gameID) {

    char board[9] = {
        '1','2','3',
        '4','5','6',
        '7','8','9'
    };

    char turn = 'X';
    int move;
    char status = 'C';

    {
        lock_guard<mutex> lock(coutMutex);
        cout << "\n[Game " << gameID << "] Started!\n";
    }

    // Send symbols
    string symbol1 =
        "{\"data\":\"X\",\"datatype\":\"symbol\"}";

    send(player1, symbol1.c_str(), symbol1.length(), 0);

    string symbol2 =
        "{\"data\":\"O\",\"datatype\":\"symbol\"}";

    send(player2, symbol2.c_str(), symbol2.length(), 0);

    usleep(50000);

    while (true) {

        int current =
            (turn == 'X') ? player1 : player2;

        int opponent =
            (turn == 'X') ? player2 : player1;

        // 11-byte packet
        char msg[11];

        memcpy(msg, board, 9);

        msg[9] = turn;
        msg[10] = status;

        string boardStr(msg, 11);

        string msg2 =
            "{\"data\":\"" +
            boardStr +
            "\",\"datatype\":\"board\"}";

        send(player1, msg2.c_str(), msg2.length(), 0);
        send(player2, msg2.c_str(), msg2.length(), 0);

        if (status == 'W' || status == 'D')
            break;

        int bytes =
            recv(current, (char*)&move, sizeof(move), 0);

        if (bytes <= 0) {

            lock_guard<mutex> lock(coutMutex);

            cout
                << "[Game "
                << gameID
                << "] Player disconnected.\n";

            break;
        }

        if (
            move < 1 ||
            move > 9 ||
            board[move - 1] == 'X' ||
            board[move - 1] == 'O'
        ) {
            continue;
        }

        board[move - 1] = turn;

        printBoard(board);

        if (checkWin(board)) {
            status = 'W';
        }
        else if (isFull(board)) {
            status = 'D';
        }
        else {
            turn = (turn == 'X') ? 'O' : 'X';
        }
    }

    close(player1);
    close(player2);

    {
        lock_guard<mutex> lock(coutMutex);

        cout
            << "[Game "
            << gameID
            << "] Game Over.\n";
    }
}

// ---------- MAIN SERVER ----------
int main() {

    // Create socket
    int serverSocket =
        socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket < 0) {
        cout << "Socket creation failed.\n";
        return 1;
    }

    // Render dynamic port
    const char* portEnv = getenv("PORT");

    int PORT =
        portEnv ? atoi(portEnv) : 8080;

    sockaddr_in serverAddr{};

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    // Bind
    if (
        bind(
            serverSocket,
            (sockaddr*)&serverAddr,
            sizeof(serverAddr)
        ) < 0
    ) {
        cout << "Bind failed.\n";
        return 1;
    }

    // Listen
    if (listen(serverSocket, SOMAXCONN) < 0) {
        cout << "Listen failed.\n";
        return 1;
    }

    cout
        << "Server running on port "
        << PORT
        << endl;

    vector<thread> gameThreads;

    vector<int> waitingPlayers;

    vector<pair<int, string>> waitingRooms;

    int gameID = 1;
    int roomCounter = 1;

    while (true) {

        int client =
            accept(serverSocket, NULL, NULL);

        if (client < 0)
            continue;

        {
            lock_guard<mutex> lock(coutMutex);

            cout << "New player connected.\n";
        }

        int option;

        int bytes =
            recv(client, (char*)&option, sizeof(option), 0);

        if (bytes <= 0) {
            close(client);
            continue;
        }

        cout << "Option: " << option << endl;

        // -------- RANDOM MATCH --------
        if (option == 1) {

            waitingPlayers.push_back(client);

            if (waitingPlayers.size() >= 2) {

                int p1 = waitingPlayers[0];
                int p2 = waitingPlayers[1];

                waitingPlayers.erase(waitingPlayers.begin());
                waitingPlayers.erase(waitingPlayers.begin());

                gameThreads.emplace_back(
                    handleGame,
                    p1,
                    p2,
                    gameID++
                );
            }
        }

        // -------- CREATE ROOM --------
        else if (option == 2) {

            string roomID =
                to_string(roomCounter++);

            waitingRooms.push_back({
                client,
                roomID
            });

            string msg =
                "{\"data\":\"" +
                roomID +
                "\",\"datatype\":\"roomID\"}";

            send(client, msg.c_str(), msg.size(), 0);

            {
                lock_guard<mutex> lock(coutMutex);

                cout
                    << "Created Room ID: "
                    << roomID
                    << endl;
            }
        }

        // -------- JOIN ROOM --------
        else if (option == 3) {

            int buffer;

            int bytes =
                recv(client, (char*)&buffer, sizeof(buffer), 0);

            if (bytes <= 0) {
                close(client);
                continue;
            }

            string joinID =
                to_string(buffer);

            cout
                << "Joining Room: "
                << joinID
                << endl;

            bool found = false;

            for (int i = 0; i < waitingRooms.size(); i++) {

                if (waitingRooms[i].second == joinID) {

                    int p1 =
                        waitingRooms[i].first;

                    waitingRooms.erase(
                        waitingRooms.begin() + i
                    );

                    gameThreads.emplace_back(
                        handleGame,
                        p1,
                        client,
                        gameID++
                    );

                    found = true;

                    break;
                }
            }

            if (!found) {

                string msg = "Room Not Found";

                send(
                    client,
                    msg.c_str(),
                    msg.size(),
                    0
                );
            }
        }
    }

    for (auto &t : gameThreads) {
        if (t.joinable())
            t.join();
    }

    close(serverSocket);

    return 0;
}