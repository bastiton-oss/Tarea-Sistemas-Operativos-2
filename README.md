#Tarea-Sistemas-Operativos-2


Compilación:
make

Ejecución:
./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]

Reproducir E1:
  for cfg in "1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 100 0 0" "8 1 200 1000 100"; do
    for i in 1 2 3 4 5; do
      ./rw cond lectores $cfg
      ./rw cond escritores $cfg
      ./rw cond fifo $cfg
      ./rw atomic escritores $cfg
    done
  done

  Reproducir E2:
  for cfg in "1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 10000 0 0" "8 1 200 1000 100"; do
    for i in 1 2 3 4 5; do
      ./rw cond escritores $cfg notraza
      ./rw atomic escritores $cfg notraza
    done
  done