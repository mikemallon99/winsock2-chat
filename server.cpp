#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <nlohmann/json.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
using json = nlohmann::json;

#pragma comment(lib, "Ws2_32.lib")

#define DEFAULT_PORT "27015"
#define DEFAULT_BUFLEN 512

struct chat_msg {
    std::string Username;
    std::string Message;
};

void ToJson(json &JsonData, const chat_msg &ChatMsg)
{
    JsonData = json{{"username", ChatMsg.Username}, {"message", ChatMsg.Message}};
}

void FromJson(const json &JsonData, chat_msg &ChatMsg)
{
    JsonData.at("username").get_to(ChatMsg.Username);
    JsonData.at("message").get_to(ChatMsg.Message);
}

int AddNewMessage(json &Database, chat_msg NewMessage)
{
    int LatestEntryIdx = (int)Database.size();
    json NewEntry = {};
    ToJson(NewEntry, NewMessage);
    Database[std::to_string(LatestEntryIdx)] = NewEntry;
    return 0;
}

void RecvMessage(SOCKET Socket, std::string &Message, fd_set *FDMaster)
{
    // Receive a new message
    const int BufSize = 4096;
    char Buf[BufSize];
    ZeroMemory(Buf, BufSize);
    int BytesIn = recv(Socket, Buf, BufSize, 0);
    if (BytesIn <= 0)
    {
        closesocket(Socket);
        FD_CLR(Socket, FDMaster);
        WSACleanup();
    }
    Message = std::string(Buf, BytesIn);
}

int main() 
{
    std::fstream f("data/database.json", std::fstream::in);
    json MessageDB = json::parse(f);
    f.close();
    std::cout << MessageDB << std::endl;

    int iResult;
    WSADATA wsaData;

    // Initialize Winsock
    iResult = WSAStartup(MAKEWORD(2,2), &wsaData);
    if (iResult != 0) {
        printf("WSAStartup failed: %d\n", iResult);
        return 1;
    }

    struct addrinfo *result = NULL, *ptr = NULL, hints;

    ZeroMemory(&hints, sizeof (hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    // Resolve the local address and port to be used by the server
    iResult = getaddrinfo(NULL, DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }

    SOCKET ListenSocket = INVALID_SOCKET;

    // Create a SOCKET for the server to listen for client connections
    ListenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);

    if (ListenSocket == INVALID_SOCKET) {
        printf("Error at socket(): %ld\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    // Setup the TCP listening socket
    iResult = bind( ListenSocket, result->ai_addr, (int)result->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        printf("bind failed with error: %d\n", WSAGetLastError());
        freeaddrinfo(result);
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    freeaddrinfo(result);

    if ( listen( ListenSocket, SOMAXCONN ) == SOCKET_ERROR ) {
        printf( "Listen failed with error: %ld\n", WSAGetLastError() );
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    fd_set FDMaster;
    FD_ZERO(&FDMaster);
    FD_SET(ListenSocket, &FDMaster);

    while (true) 
    {
        fd_set FDCopy = FDMaster;

        int SocketCount = select(0, &FDCopy, nullptr, nullptr, nullptr);

        for (int SelectedSocketIdx = 0; SelectedSocketIdx < SocketCount; SelectedSocketIdx++)
        {
            SOCKET SelectedSocket = FDCopy.fd_array[SelectedSocketIdx];
            if (SelectedSocket == ListenSocket)
            {
                // Accept new connection
                SOCKET ClientSocket = accept(SelectedSocket, nullptr, nullptr);

                // Add the new connection to the list of connected clients
                FD_SET(ClientSocket, &FDMaster);
                std::cout << "New client connected" << std::endl;

                // Wait to get the username
                std::string Username;
                RecvMessage(ClientSocket, Username, &FDMaster);
                std::cout << "Accepted new connection from " << Username << std::endl;

                // SEnd a welcome message to the connected client
                std::stringstream WelcomeMsg;
                WelcomeMsg << "Welcome to the chat server " << Username << "!";
                json WelcomeMsgJson = {
                    {"username", "Server"},
                    {"message", WelcomeMsg.str()}
                };
                json JoinJson = MessageDB;
                JoinJson.push_back(WelcomeMsgJson);
                std::string JoinPayload = JoinJson.dump();
                send(ClientSocket, JoinPayload.c_str(), (int)JoinPayload.size() + 1, 0);

                // TODO: Broadcast that we have a new connection
            }
            else {
                std::string ChatMsg;
                RecvMessage(SelectedSocket, ChatMsg, &FDMaster);
                // Send message to other clients, def not the listening socket
                std::cout << ChatMsg << std::endl;
                for (unsigned int OtherClientIdx = 0; OtherClientIdx < FDMaster.fd_count; OtherClientIdx++)
                {
                    SOCKET OtherClientSocket = FDMaster.fd_array[OtherClientIdx];
                    if (OtherClientSocket != ListenSocket && OtherClientSocket != SelectedSocket)
                    {
                        send(OtherClientSocket, ChatMsg.c_str(), (int)ChatMsg.size() + 1, 0);
                    }
                }

                // Dump the message database back to the file
                json ChatMsgJson = json::parse(ChatMsg);
                MessageDB.push_back(ChatMsgJson);
                std::fstream DBFileHandle("data/database.json", std::fstream::out);
                DBFileHandle << MessageDB.dump();
                DBFileHandle.close();
            }
        }
    }

    // No longer need server socket
    closesocket(ListenSocket);
    WSACleanup();

    return 0;
}

    /*while (true) {*/
    /*    SOCKET ClientSocket;*/
    /*    ClientSocket = INVALID_SOCKET;*/
    /*    // Accept a client socket*/
    /*    ClientSocket = accept(ListenSocket, NULL, NULL);*/
    /*    if (ClientSocket == INVALID_SOCKET) {*/
    /*        printf("accept failed: %d\n", WSAGetLastError());*/
    /*        closesocket(ListenSocket);*/
    /*        WSACleanup();*/
    /*        return 1;*/
    /*    }*/
    /*    char recvbuf[DEFAULT_BUFLEN];*/
    /*    int iResult, iSendResult;*/
    /*    int recvbuflen = DEFAULT_BUFLEN;*/
    /**/
    /*    // Receive until the peer shuts down the connection*/
    /*    do {*/
    /**/
    /*        iResult = recv(ClientSocket, recvbuf, recvbuflen, 0);*/
    /*        if (iResult > 0) {*/
    /*            printf("Bytes received: %d\n", iResult);*/
    /**/
    /*            recvbuf[iResult] = 0;*/
    /*            printf("payload: %s\n", recvbuf);*/
    /**/
    /*            std::string msg_string = recvbuf;*/
    /*            std::cout << msg_string << std::endl;*/
    /*            json JsonPayload = json::parse(msg_string);*/
    /*            chat_msg NewMsg = {};*/
    /*            FromJson(JsonPayload, NewMsg);*/
    /*            printf("username: %s\n", NewMsg.Username.c_str());*/
    /*            printf("message: %s\n", NewMsg.Message.c_str());*/
    /**/
    /*            /*AddNewMessage(MessageDB, NewMsg);*/
    /**/
    /*            // Echo the buffer back to the sender*/
    /*            // Client will append this to their local log*/
    /*            iSendResult = send(ClientSocket, recvbuf, iResult, 0);*/
    /*            if (iSendResult == SOCKET_ERROR) {*/
    /*                printf("send failed: %d\n", WSAGetLastError());*/
    /*                closesocket(ClientSocket);*/
    /*                WSACleanup();*/
    /*                return 1;*/
    /*            }*/
    /*            printf("Bytes sent: %d\n", iSendResult);*/
    /*        } else if (iResult == 0)*/
    /*            printf("Connection closing...\n");*/
    /*        else {*/
    /*            printf("recv failed: %d\n", WSAGetLastError());*/
    /*            closesocket(ClientSocket);*/
    /*            WSACleanup();*/
    /*            return 1;*/
    /*        }*/
    /**/
    /*    } while (iResult > 0);*/
    /*}*/

