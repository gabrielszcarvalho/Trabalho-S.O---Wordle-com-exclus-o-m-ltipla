#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <ctype.h>

// Conteudo de common.h
#define PORT 51171
#define BUFFER_SIZE 512
#define MAX_WORD_LENGTH 5 // Palavra fixa de 5 letras
#define MAX_GUESSES 6 // Limite de tentativas

typedef enum {
    ACTION_WORD,
    ACTION_GUESS,
    ACTION_FEEDBACK,
    ACTION_TURN,
    ACTION_WIN,
    ACTION_QUIT,
    ACTION_ERROR,
    ACTION_DEFINE_P1, // Sinal para P1 definir a palavra
    ACTION_DEFINE_P2  // Sinal para P2 definir a palavra
} ActionCode;

typedef struct {
    char guess[MAX_WORD_LENGTH + 1];
    char feedback[MAX_WORD_LENGTH * 2]; // Para a máscara formatada (X E R X X)
} GuessHistory;

GuessHistory history_p2[MAX_GUESSES]; // Histórico de chutes do P2
int guess_count_p2 = 0;

void clear_input_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void clear_screen() {
    system("cls"); // Comando para limpar a tela no Windows
}

void display_history_p2() {
    printf("\n--- HISTORICO DE JOGADAS (P2 - Voce) ---\n");
    for (int i = 0; i < guess_count_p2; i++) {
        printf("Tentativa %d: %s -> %s\n", i + 1, history_p2[i].guess, history_p2[i].feedback);
    }
    printf("----------------------------------------\n");
}

int validate_word(const char *word, int length) {
    if (strlen(word) != length) {
        return 0;
    }
    for (int i = 0; i < length; i++) {
        if (!isalpha(word[i])) {
            return 0;
        }
    }
    return 1;
}

int calculate_feedback(const char *secret_word, const char *guess, int length, char *feedback_mask) {
    int correct_count = 0;
    for (int i = 0; i < length; i++) {
        if (toupper(secret_word[i]) == toupper(guess[i])) {
            feedback_mask[i] = toupper(guess[i]);
            correct_count++;
        } else {
            feedback_mask[i] = 'X';
        }
    }
    feedback_mask[length] = '\0';
    return correct_count;
}

void format_mask_with_spaces(const char *mask, char *output) {
    int len = strlen(mask);
    for (int i = 0; i < len; i++) {
        output[i * 2] = mask[i];
        if (i < len - 1) {
            output[i * 2 + 1] = ' ';
        }
    }
    output[len * 2 - 1] = '\0';
}

#pragma comment(lib, "ws2_32.lib")

char secret_word_p2[MAX_WORD_LENGTH + 1];
char secret_word_p1[MAX_WORD_LENGTH + 1];
int word_length = MAX_WORD_LENGTH;
int current_turn = 0;
int p1_word_set = 0;
int p2_word_set = 0;
int game_started = 0;

void send_message(SOCKET socket_fd, ActionCode action, const char *data) {
    char buffer[BUFFER_SIZE];
    const char *action_str;
    switch (action) {
        case ACTION_WORD: action_str = "WORD"; break;
        case ACTION_GUESS: action_str = "GUESS"; break;
        case ACTION_FEEDBACK: action_str = "FEEDBACK"; break;
        case ACTION_TURN: action_str = "TURN"; break;
        case ACTION_WIN: action_str = "WIN"; break;
        case ACTION_QUIT: action_str = "QUIT"; break;
        case ACTION_ERROR: action_str = "ERROR"; break;
        case ACTION_DEFINE_P1: action_str = "DEFINE_P1"; break;
        case ACTION_DEFINE_P2: action_str = "DEFINE_P2"; break;
        default: action_str = "UNKNOWN"; break;
    }
    snprintf(buffer, BUFFER_SIZE, "%s|%s", action_str, data ? data : "");
    send(socket_fd, buffer, (int)strlen(buffer), 0);
}

void define_secret_word_p2(SOCKET client_socket) {
    char input[MAX_WORD_LENGTH + 2];
    clear_screen();
    printf("\n--- DEFINIR PALAVRA SECRETA (P2 - Voce) ---\n");
    printf("O jogo e de 5 letras. Digite sua palavra secreta: ");
    while (1) {
        if (fgets(input, sizeof(input), stdin) == NULL) {
            clear_input_buffer();
            continue;
        }
        input[strcspn(input, "\n")] = 0;
        if (validate_word(input, word_length)) {
            strncpy(secret_word_p2, input, word_length);
            secret_word_p2[word_length] = '\0';
            printf("P2: Sua palavra secreta definida.\n");
            p2_word_set = 1;
            send_message(client_socket, ACTION_WORD, secret_word_p2);
            break;
        } else {
            printf("Palavra invalida. Deve ter 5 letras e conter apenas letras. Tente novamente: ");
        }
    }
}

void p2_play(SOCKET client_socket) {
    char guess[MAX_WORD_LENGTH + 2];
    clear_screen();
    display_history_p2();
    printf("\n--- SUA VEZ DE JOGAR (P2 - Voce) ---\n");
    printf("Palavra do adversario tem 5 letras. Digite sua tentativa: ");
    while (1) {
        if (fgets(guess, sizeof(guess), stdin) == NULL) {
            clear_input_buffer();
            continue;
        }
        guess[strcspn(guess, "\n")] = 0;
        if (validate_word(guess, word_length)) {
            break;
        } else {
            printf("Tentativa invalida. Deve ter 5 letras e conter apenas letras. Tente novamente: ");
        }
    }
    send_message(client_socket, ACTION_GUESS, guess);
    printf("P2: Tentativa enviada: %s\n", guess);
    current_turn = 3; // Aguardando feedback
}

void process_message(SOCKET client_socket, const char *message) {
    char *message_copy = _strdup(message);
    char *action_str = strtok(message_copy, "|");
    char *data = strtok(NULL, "");
    if (!action_str) {
        free(message_copy);
        return;
    }

    if (strcmp(action_str, "TURN") == 0) {
        if (data) {
            current_turn = atoi(data);
            if (current_turn == 1) {
                clear_screen();
                display_history_p2();
                printf("\n--- VEZ DO JOGADOR 1 (ADVERSARIO) ---\n");
                printf("P2: Aguardando jogada do adversario (P1)...\n");
            }
        }
    } else if (strcmp(action_str, "GUESS") == 0) {
        if (data && validate_word(data, word_length)) {
            clear_screen();
            printf("\n--- TENTATIVA DO ADVERSARIO (P1) ---\n");
            printf("Tentativa: %s\n", data);
            char feedback_mask[MAX_WORD_LENGTH + 1];
            char feedback_data[BUFFER_SIZE];
            calculate_feedback(secret_word_p2, data, word_length, feedback_mask);
            if (_stricmp(data, secret_word_p2) == 0) {
                printf("P2: O P1 acertou sua palavra secreta! Voce perdeu.\n");
                send_message(client_socket, ACTION_WIN, "1");
                current_turn = 0;
            } else {
                char formatted_mask[MAX_WORD_LENGTH * 2];
                format_mask_with_spaces(feedback_mask, formatted_mask);
                snprintf(feedback_data, BUFFER_SIZE, "%s|%d", formatted_mask, 0);
                send_message(client_socket, ACTION_FEEDBACK, feedback_data);
                current_turn = 2;
                send_message(client_socket, ACTION_TURN, "2");
            }
        } else {
            send_message(client_socket, ACTION_ERROR, "Tentativa do P1 invalida.");
            current_turn = 1;
            send_message(client_socket, ACTION_TURN, "1");
        }
    } else if (strcmp(action_str, "FEEDBACK") == 0) {
        if (data) {
            char *mask = strtok(data, "|");
            char *count_str = strtok(NULL, "");
            if (mask && count_str) {
                // Adiciona ao histórico
                if (guess_count_p2 < MAX_GUESSES) {
                    strncpy(history_p2[guess_count_p2].guess, "ULTIMA TENTATIVA", MAX_WORD_LENGTH); // Não temos a tentativa aqui, apenas o feedback
                    strncpy(history_p2[guess_count_p2].feedback, mask, MAX_WORD_LENGTH * 2);
                    guess_count_p2++;
                }
                
                clear_screen();
                display_history_p2();
                printf("\n--- FEEDBACK DA SUA TENTATIVA (P2) ---\n");
                printf("Mascara: %s\n", mask);
            }
            current_turn = 3;
        }
    } else if (strcmp(action_str, "WIN") == 0) {
        if (data) {
            int winner = atoi(data);
            clear_screen();
            if (winner == 2) {
                 printf("\n!!! PARABENS, VOCE VENCEU O JOGO !!!\n");
            } else {
                 printf("\n!!! VOCE PERDEU, O ADVERSARIO VENCEU !!!\n");
            }
            current_turn = 0;
        }
    } else if (strcmp(action_str, "ERROR") == 0) {
        if (data) {
            printf("\n!!! ERRO: %s !!!\n", data);
        }
    } else if (strcmp(action_str, "QUIT") == 0) {
        printf("P2: Adversario solicitou o encerramento.\n");
        current_turn = 0;
    } else if (strcmp(action_str, "DEFINE_P2") == 0) {
        define_secret_word_p2(client_socket);
    } else if (strcmp(action_str, "WORD") == 0) {
        if (data && validate_word(data, word_length)) {
            strncpy(secret_word_p1, data, word_length);
            secret_word_p1[word_length] = '\0';
            printf("P2: Palavra secreta do P1 recebida.\n");
            p1_word_set = 1;
        }
    }
    free(message_copy);
}

void pause_and_exit(int status) {
    printf("\nPressione qualquer tecla para sair...");
    getchar();
    exit(status);
}

int main() {
    WSADATA winsocketsDados;
    SOCKET client_socket = INVALID_SOCKET;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE] = {0};
    int bytes_received;

    clear_screen();
    if (WSAStartup(MAKEWORD(2, 2), &winsocketsDados) != 0) {
        printf("Falha ao inicializar o Winsock\n");
        pause_and_exit(1);
    }
    printf("WSAStartup carregado com sucesso\n");

    client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client_socket == INVALID_SOCKET) {
        printf("Erro ao criar o socket: %d\n", WSAGetLastError());
        WSACleanup();
        pause_and_exit(1);
    }
    printf("Socket criado com sucesso\n");

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    printf("Tentando conectar ao servidor na porta %d...\n", PORT);
    if (connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        printf("Erro ao conectar ao servidor: %d\n", WSAGetLastError());
        closesocket(client_socket);
        WSACleanup();
        pause_and_exit(1);
    }
    printf("Conectado ao servidor.\n");

    current_turn = 99;

    while (current_turn != 0) {
        if (current_turn == 2) {
            p2_play(client_socket);
        } else if (current_turn == 1) {
            // Vez do P1 (Server) - P2 aguarda
            // A mensagem de espera já é exibida no process_message(TURN)
        } else if (current_turn == 3) {
            clear_screen();
            display_history_p2();
            printf("\nP2: Aguardando feedback do adversario (P1)...\n");
        }

        bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';
            process_message(client_socket, buffer);
        } else if (bytes_received == 0) {
            printf("P2: Adversario desconectou.\n");
            current_turn = 0;
        } else {
            printf("Erro ao receber dados: %d\n", WSAGetLastError());
            current_turn = 0;
        }
    }

    printf("Cliente: Jogo encerrado.\n");
    closesocket(client_socket);
    WSACleanup();
    pause_and_exit(0);
    return 0;
}
