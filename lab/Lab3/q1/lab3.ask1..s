.data
prompt:     .asciz "Input a string of up to 32 chars long: "
prompt_len  = . - prompt - 1

res_msg:    .asciz "Result is: "
res_len     = . - res_msg - 1

exit_msg:   .asciz "Exiting....\n"
exit_len    = . - exit_msg - 1

newline:    .byte '\n'

.bss
.align 4
buffer:     .skip 33        @ 32 χαρακτήρες + 1 για το null terminator ('\0')
char_tmp:   .skip 1         @ Προσωρινός χώρος για ανάγνωση 1 byte

.text
.align 4
.global main
.type main, %function

main:
main_loop:
    @ 1. Εκτύπωση μηνύματος προτροπής (sys_write)
    mov r7, #4
    mov r0, #1              @ stdout
    ldr r1, =prompt
    mov r2, #prompt_len
    svc #0

    @ 2. Ανάγνωση εισόδου έως '\n' (αποθήκευση έως 32 χαρακτήρων)
    ldr r4, =buffer         @ r4 = δείκτης στην αρχή του buffer
    mov r5, #0              @ r5 = μετρητής αποθηκευμένων χαρακτήρων

read_loop:
    mov r7, #3              @ sys_read
    mov r0, #0              @ stdin
    ldr r1, =char_tmp
    mov r2, #1              @ ανάγνωση 1 byte
    svc #0

    cmp r0, #0              @ Έλεγχος για EOF ή σφάλμα
    ble exit_prog

    ldrb r3, [r1]           @ Φόρτωση του χαρακτήρα που διαβάστηκε
    cmp r3, #'\n'           @ Τέλος γραμμής;
    beq read_done

    cmp r5, #32             @ Αν έχουμε ήδη 32 χαρακτήρες, αγνόησε τους υπόλοιπους
    strltb r3, [r4, r5]     @ Αποθήκευση μόνο αν r5 < 32
    addlt r5, r5, #1        @ Αύξηση μετρητή μόνο αν r5 < 32
    b read_loop

read_done:
    mov r3, #0
    strb r3, [r4, r5]       @ Προσθήκη null terminator ('\0')

    @ 3. Έλεγχος τερματισμού: μήκος == 1 και χαρακτήρας 'Q' ή 'q'
    cmp r5, #1
    bne do_transform
    ldrb r3, [r4]
    orr r3, r3, #0x20       @ Μετατροπή 'Q' -> 'q'
    cmp r3, #'q'
    beq exit_prog

do_transform:
    @ 4. Κλήση της συνάρτησης μετατροπής
    mov r0, r4              @ Όρισμα: διεύθυνση του buffer
    bl transform

    @ 5. Εκτύπωση "Result is: "
    mov r7, #4
    mov r0, #1
    ldr r1, =res_msg
    mov r2, #res_len
    svc #0

    @ Εκτύπωση μετασχηματισμένης συμβολοσειράς
    mov r7, #4
    mov r0, #1
    mov r1, r4
    mov r2, r5              @ Μήκος συμβολοσειράς
    svc #0

    @ Εκτύπωση αλλαγής γραμμής
    mov r7, #4
    mov r0, #1
    ldr r1, =newline
    mov r2, #1
    svc #0

    b main_loop

exit_prog:
    @ Εκτύπωση "Exiting...." και τερματισμός (sys_exit)
    mov r7, #4
    mov r0, #1
    ldr r1, =exit_msg
    mov r2, #exit_len
    svc #0

    mov r7, #1              @ sys_exit
    mov r0, #0              @ exit code 0
    svc #0

@ =====================================================================
@ Συνάρτηση: transform(char *str)
@ Όρισμα: r0 = δείκτης σε null-terminated συμβολοσειρά
@ Ελαχιστοποιημένο σώμα (15 εντολές) με χρήση ARM conditional execution
@ =====================================================================
.type transform, %function
transform:
    ldrb r1, [r0]           @ Φόρτωση τρέχοντος χαρακτήρα
    cmp r1, #0              @ Έλεγχος για '\0'
    bxeq lr                 @ Επιστροφή αν τελείωσε η συμβολοσειρά

    sub r2, r1, #'0'        @ Έλεγχος αν είναι ψηφίο '0'-'9'
    cmp r2, #9              @ Unsigned σύγκριση (καλύπτει < '0' και > '9')
    bhi check_alpha         @ Αν δεν είναι ψηφίο, έλεγξε αν είναι γράμμα

    cmp r2, #4              @ Διαχωρισμός ['0'-'4'] και ['5'-'9']
    addle r1, r1, #5        @ '0'-'4' -> '5'-'9'
    subgt r1, r1, #5        @ '5'-'9' -> '0'-'4'
    b store_char

check_alpha:
    orr r2, r1, #0x20       @ Φέρνει 'A'-'Z' σε 'a'-'z' (τα 'a'-'z' μένουν ίδια)
    sub r2, r2, #'a'        @ Έλεγχος εύρους ['a'-'z']
    cmp r2, #25             @ Unsigned σύγκριση (0..25)
    eorls r1, r1, #0x20     @ Αν είναι γράμμα, αντιστροφή bit 5 (A<->a)

store_char:
    strb r1, [r0], #1       @ Αποθήκευση και αύξηση δείκτη r0 κατά 1
    b transform