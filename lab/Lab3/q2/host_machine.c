#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <serial_port> (e.g. /dev/pts/7)\n", argv[0]);
        return 1;
    }

    // 1. Άνοιγμα σειριακής θύρας (blocking mode)
    int fd = open(argv[1], O_RDWR | O_NOCTTY);
    if (fd < 0) {
        perror("Error opening serial port");
        return 1;
    }

    // 2. Παραμετροποίηση termios (Raw mode, 9600 baud)
    struct termios options;
    tcgetattr(fd, &options);
    cfmakeraw(&options);
    cfsetispeed(&options, B9600);
    cfsetospeed(&options, B9600);
    tcsetattr(fd, TCSANOW, &options);

    // Καθαρισμός τυχόν παλιών δεδομένων στον buffer
    tcflush(fd, TCIOFLUSH);

    // 3. Ανάγνωση string από τον χρήστη (έως 64 χαρακτήρες)
    char input[66]; // 64 chars + '\n' + '\0'
    printf("Please give a string to send to guest:\n");
    if (fgets(input, sizeof(input), stdin) == NULL) {
        close(fd);
        return 1;
    }

    // Βεβαιωνόμαστε ότι τελειώνει σε '\n' για να ξέρει ο guest πότε να σταματήσει
    size_t len = strlen(input);
    if (len > 0 && input[len - 1] != '\n') {
        input[len] = '\n';
        len++;
    }

    // 4. Αποστολή string στον Guest
    if (write(fd, input, len) < 0) {
        perror("Error writing to serial port");
        close(fd);
        return 1;
    }

    // 5. Αναμονή για την απάντηση (2 bytes: [χαρακτήρας, συχνότητα])
    unsigned char response[2];
    int bytes_read = 0;
    while (bytes_read < 2) {
        int n = read(fd, response + bytes_read, 2 - bytes_read);
        if (n < 0) {
            perror("Error reading from serial port");
            close(fd);
            return 1;
        }
        bytes_read += n;
    }

    // 6. Εκτύπωση αποτελέσματος
    printf("\nThe most frequent character is\n\"%c\"\nand it appeared %d times.\n",
           response[0], response[1]);

    close(fd);
    return 0;
}