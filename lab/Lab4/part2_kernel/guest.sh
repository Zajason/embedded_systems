#!/bin/bash
# ssh/scp to the QEMU guest (run_qemu.sh must be running). Password: root.
#   ./guest.sh                      interactive shell
#   ./guest.sh run 'uname -a'       run a command
#   ./guest.sh put file... [dir]    copy files to the guest (default: /root)
#   ./guest.sh get remote_path...   copy files from the guest to the current directory
# Wheezy's OpenSSH 6.0 only offers algorithms that new clients disable by default.
OPTS=(-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR
      -o HostKeyAlgorithms=+ssh-rsa -o PubkeyAcceptedAlgorithms=+ssh-rsa
      -o KexAlgorithms=+diffie-hellman-group14-sha1,diffie-hellman-group1-sha1)
# key made for the guest (SETUP.md); without it ssh asks for the password
KEY=${LAB4_WORK:-$HOME/lab4}/qemu/id_lab4
[ -f "$KEY" ] && OPTS+=(-i "$KEY" -o IdentitiesOnly=yes)
case "$1" in
    "")  exec ssh "${OPTS[@]}" -p 22223 root@127.0.0.1 ;;
    run) shift; exec ssh "${OPTS[@]}" -p 22223 root@127.0.0.1 "$@" ;;
    put) shift; dest=/root; [ $# -gt 1 ] && { dest=${!#}; set -- "${@:1:$#-1}"; }
         exec scp -O "${OPTS[@]}" -P 22223 "$@" root@127.0.0.1:"$dest" ;;
    get) shift; exec scp -O "${OPTS[@]}" -P 22223 "${@/#/root@127.0.0.1:}" . ;;
    *)   echo "usage: $0 [run cmd | put files [dir] | get files]"; exit 1 ;;
esac
