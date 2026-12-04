# Fonctions communes aux scripts test_asan.sh et test_valgrind.sh (a inclure avec 'source').

total=0
echec=0

# empreintes <sortie d'un programme> : extrait les empreintes simulation + images
empreintes() { echo "$1" | grep -E "Empreinte (simulation|images)" | sed -E 's/.*: *//' | tr '\n' ' '; }

# lancer <variable de sortie> <commande...> : execute, sans les octets nuls, et memorise le code retour
lancer() {
    local __var=$1; shift
    local __sortie
    __sortie=$( { "$@" 2>&1; echo "__CODE__$?"; } | tr -d '\0')
    LAST_CODE=${__sortie##*__CODE__}
    printf -v "$__var" '%s' "${__sortie%__CODE__*}"
}

# resultat <description> <ok 0/1> <details> : affiche OK / ECHEC et compte
resultat() {
    total=$((total + 1))
    if [ "$2" -eq 0 ]; then
        echo "OK     $1"
    else
        echec=$((echec + 1))
        echo "ECHEC  $1"
        [ -n "${3:-}" ] && echo "$3" | head -25 | sed 's/^/        /'
    fi
}

# defaut_sanitizer <sortie> : 0 si la sortie contient une erreur ASan / UBSan / valgrind
defaut_sanitizer() {
    echo "$1" | grep -qE "ERROR: (Address|Leak)Sanitizer|runtime error:|^==[0-9]+== (Invalid|Conditional|Use of uninit|Mismatched|Syscall param)|^==[0-9]+== .*Process terminating" && return 0
    return 1
}

fin() {
    echo
    echo "$total executions, $echec echec(s)"
    [ "$echec" -eq 0 ]
}
