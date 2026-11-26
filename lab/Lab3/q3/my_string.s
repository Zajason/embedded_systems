.text
.arm
.align 4

/* =========================================================================
 * size_t strlen(const char *s)
 * Είσοδος: r0 = δείκτης s
 * Έξοδος:  r0 = μήκος της συμβολοσειράς (χωρίς το '\0')
 * ========================================================================= */
.global strlen
.type strlen, %function
strlen:
    add     r1, r0, #1          @ r1 = s + 1 (προεξοφλεί την +1 αύξηση του '\0')
strlen_loop:
    ldrb    r2, [r0], #1        @ r2 = *r0; r0++ (post-indexed)
    cmp     r2, #0              @ Έλεγχος αν φτάσαμε στον τερματικό χαρακτήρα '\0'
    bne     strlen_loop         @ Αν r2 != 0, συνέχισε στον επόμενο χαρακτήρα
    sub     r0, r0, r1          @ Μήκος = (s + len + 1) - (s + 1) = len
    bx      lr                  @ Επιστροφή (ARM/Thumb safe)

/* =========================================================================
 * char *strcpy(char *dest, const char *src)
 * Είσοδος: r0 = dest, r1 = src
 * Έξοδος:  r0 = αρχικός δείκτης dest
 * ========================================================================= */
.global strcpy
.type strcpy, %function
strcpy:
    mov     r2, r0              @ r2 = dest (ο r0 μένει άθικτος για την επιστροφή)
strcpy_loop:
    ldrb    r3, [r1], #1        @ r3 = *src; src++
    strb    r3, [r2], #1        @ *dest_ptr = r3; dest_ptr++ (αντιγράφει και το '\0')
    cmp     r3, #0              @ Έλεγχος αν αντιγράφηκε το '\0'
    bne     strcpy_loop         @ Αν όχι, συνέχισε την αντιγραφή
    bx      lr                  @ Επιστροφή με r0 = αρχικό dest

/* =========================================================================
 * char *strcat(char *dest, const char *src)
 * Είσοδος: r0 = dest, r1 = src
 * Έξοδος:  r0 = αρχικός δείκτης dest
 * ========================================================================= */
.global strcat
.type strcat, %function
strcat:
    sub     r2, r0, #1          @ r2 = dest - 1 (ώστε η 1η pre-indexed ανάγνωση να δείξει στο dest[0])
strcat_find_end:
    ldrb    r3, [r2, #1]!       @ Προ-αύξηση: r2++; r3 = *r2 (pre-indexed με writeback)
    cmp     r3, #0              @ Βρήκαμε το '\0' στο τέλος της dest;
    bne     strcat_find_end     @ Αν όχι, προχώρα στο επόμενο byte
    b       strcpy_loop         @ Ο r2 δείχνει ακριβώς πάνω στο '\0' -> αντιγραφή src μέσω strcpy_loop

/* =========================================================================
 * int strcmp(const char *s1, const char *s2)
 * Είσοδος: r0 = s1, r1 = s2
 * Έξοδος:  r0 = <0 αν s1<s2, 0 αν s1==s2, >0 αν s1>s2 (ως unsigned char)
 * ========================================================================= */
.global strcmp
.type strcmp, %function
strcmp:
strcmp_loop:
    ldrb    r2, [r0], #1        @ r2 = (unsigned char)*s1; s1++
    ldrb    r3, [r1], #1        @ r3 = (unsigned char)*s2; s2++
    cmp     r2, #1              @ Αν r2 == 0 -> Z=0, C=0 (LO). Αν r2 >= 1 -> C=1 (HS)
    cmphs   r2, r3              @ Εκτελείται ΜΟΝΟ αν r2 >= 1: συγκρίνει r2 με r3
    beq     strcmp_loop         @ Επανάληψη ΜΟΝΟ αν r2 >= 1 ΚΑΙ r2 == r3 (Z=1)
    sub     r0, r2, r3          @ Επιστροφή διαφοράς (r2 - r3)
    bx      lr                  @ Επιστροφή