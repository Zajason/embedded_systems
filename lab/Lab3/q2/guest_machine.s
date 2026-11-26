.data
dev_path:   .asciz "/dev/ttyAMA0"

@ Δομή termios (ARM Linux):
@ c_iflag, c_oflag, c_cflag, c_lflag (4 words)
@ c_line (1 byte), c_cc[32] (32 bytes), padding (3 bytes -> aligned to word)
@ c_ispeed, c_ospeed (2 words)
tio_old:    .space 64, 0
tio_new:    .space 64, 0

.bss
.align 4
freq:       .skip 256       @ Πίνακας συχνοτήτων για όλους τους κωδικούς byte 0..255
rx_buf:     .skip 66        @ Buffer λήψης έως 64 chars + '\n' + '\0'
tx_reply:   .skip 2         @ [0] = χαρακτήρας μέγιστης συχνότητας, [1] = πλήθος

.text
.align 4
.global main
.type main, %function

@ Linux ARM EABI syscall numbers:
@ sys_open  = 5
@ sys_read  = 3
@ sys_write = 4
@ sys_close = 6
@ sys_ioctl = 54
@ TCGETS    = 0x5401
@ TCSETS    = 0x5402
@ O_RDWR    = 2, O_NOCTTY = 0x100

main:
    push {r4, r5, r6, r7, lr}

    @ 1. Άνοιγμα /dev/ttyAMA0 με O_RDWR | O_NOCTTY (0x102)
    mov r7, #5
    ldr r0, =dev_path
    mov r1, #0x102
    mov r2, #0
    svc #0
    cmp r0, #0
    blt prog_exit
    mov r4, r0              @ r4 = serial fd

    @ 2. Ανάγνωση τρεχουσών ρυθμίσεων termios (TCGETS) και ρύθμιση raw 9600 8N1
    mov r7, #54             @ sys_ioctl
    mov r0, r4
    ldr r1, =0x5401         @ TCGETS
    ldr r2, =tio_old
    svc #0

    @ Αντιγραφή tio_old -> tio_new
    ldr r0, =tio_old
    ldr r1, =tio_new
    mov r2, #0
cp_tio:
    ldr r3, [r0, r2]
    str r3, [r1, r2]
    add r2, r2, #4
    cmp r2, #64
    blt cp_tio

    @ Raw flags: c_iflag = 0, c_oflag = 0, c_lflag = 0
    ldr r0, =tio_new
    mov r1, #0
    str r1, [r0, #0]        @ c_iflag = 0
    str r1, [r0, #4]        @ c_oflag = 0
    str r1, [r0, #12]       @ c_lflag = 0

    @ c_cflag: B9600 (015 octal = 0x0d) | CS8 (060 octal = 0x30) | CREAD (0x80) | CLOCAL (0x800)
    ldr r2, [r0, #8]
    bic r2, r2, #0x1f       @ καθαρισμός baud bits
    bic r2, r2, #0x30       @ καθαρισμός CSIZE
    orr r2, r2, #0x3d       @ CS8 | B9600
    orr r2, r2, #0x880      @ CREAD | CLOCAL
    str r2, [r0, #8]

    @ VMIN = 1 (offset 17 = 5 + 12), VTIME = 0 (offset 18 = 5 + 13)
    mov r2, #1
    strb r2, [r0, #17]
    mov r2, #0
    strb r2, [r0, #18]

    @ Εφαρμογή ρυθμίσεων (TCSETS)
    mov r7, #54
    mov r0, r4
    ldr r1, =0x5402         @ TCSETS
    ldr r2, =tio_new
    svc #0

    @ 3. Μηδενισμός πίνακα συχνοτήτων (256 bytes)
    ldr r0, =freq
    mov r1, #0
    mov r2, #0
clr_freq:
    strb r1, [r0, r2]
    add r2, r2, #1
    cmp r2, #256
    blt clr_freq

    @ 4. Ανάγνωση συμβολοσειράς από τη σειριακή έως '\n' (max 64 χαρακτήρες)
    ldr r5, =rx_buf
    mov r6, #0              @ πλήθος αποθηκευμένων χαρακτήρων

rx_loop:
    mov r7, #3              @ sys_read
    mov r0, r4
    add r1, r5, r6
    mov r2, #1
    svc #0
    cmp r0, #0
    ble rx_done

    ldrb r3, [r5, r6]
    cmp r3, #'\n'
    beq rx_done
    cmp r3, #'\r'
    beq rx_done

    cmp r6, #64
    addlt r6, r6, #1
    b rx_loop

rx_done:
    mov r3, #0
    strb r3, [r5, r6]       @ null terminator

    @ 5. Καταμέτρηση συχνοτήτων (εξαιρείται το κενό ASCII 32)
    ldr r0, =freq
    mov r1, #0              @ δείκτης στο rx_buf
cnt_loop:
    ldrb r2, [r5, r1]
    cmp r2, #0
    beq find_best
    cmp r2, #32             @ εξαίρεση κενού χαρακτήρα (ASCII 32)
    beq cnt_next

    ldrb r3, [r0, r2]
    add r3, r3, #1
    strb r3, [r0, r2]

cnt_next:
    add r1, r1, #1
    b cnt_loop

    @ 6. Εύρεση μέγιστης συχνότητας (με tie-break τον μικρότερο ASCII κωδικό)
    @ r1 = τρέχων ASCII κωδικός (0..255), r2 = καλύτερος χαρακτήρας, r3 = μέγιστη συχνότητα
find_best:
    mov r1, #0
    mov r2, #0
    mov r3, #0

scan_loop:
    ldrb r12, [r0, r1]
    cmp r12, r3
    ble scan_next           @ μόνο αν r12 > r3 αλλάζουμε (ώστε σε ισότητα να μένει ο μικρότερος ASCII)
    mov r3, r12
    mov r2, r1

scan_next:
    add r1, r1, #1
    cmp r1, #256
    blt scan_loop

    @ Αποθήκευση απάντησης [best_char, max_count] και αποστολή στον host
    ldr r1, =tx_reply
    strb r2, [r1, #0]
    strb r3, [r1, #1]

    mov r7, #4              @ sys_write
    mov r0, r4
    ldr r1, =tx_reply
    mov r2, #2
    svc #0

    @ Κλείσιμο σειριακής
    mov r7, #6              @ sys_close
    mov r0, r4
    svc #0

prog_exit:
    mov r7, #1              @ sys_exit
    mov r0, #0
    svc #0
    pop {r4, r5, r6, r7, lr}