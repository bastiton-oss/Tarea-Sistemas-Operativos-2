# Tarea 2: Lectores y escritores



## Compilación
```bash
make
```

## Ejecución
```bash
./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]
```

## Reproducir E1
Ejecuta 5 veces cada configuración y política:

```bash
for cfg in "1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 100 0 0" "8 1 200 1000 100"; do
  for i in 1 2 3 4 5; do
    ./rw cond lectores $cfg
    ./rw cond escritores $cfg
    ./rw cond fifo $cfg
    ./rw atomic escritores $cfg
  done
done
```



## Reproducir E2
Ejecuta 5 veces cada configuración en política `escritores` con `notraza`:

```bash
for cfg in "1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 10000 0 0" "8 1 200 1000 100"; do
  for i in 1 2 3 4 5; do
    ./rw cond escritores $cfg notraza
    ./rw atomic escritores $cfg notraza
  done
done
```
## Fragmentos de traza del anexo

El programa tools/trazas_anexo.cpp ejecuta el monitor con una politica, verifica la traza con verificar_traza() y muestra un fragmento alrededor del primer evento que cuenta como evidencia de la regla de prioridad.

## Compilacion:

```bash
    g++ -std=c++17 -O2 -Wall -Wextra -pthread -Isrc tools/trazas_anexo.cpp src/monitor_rw.cpp src/monitor_fifo.cpp src/verificador.cpp -o trazas_anexo
```

## Ejecucion (una vez por politica):

```bash
    ./trazas_anexo lectores 8 1 200 1000 100
    ./trazas_anexo escritores 2 6 100 500 200
    ./trazas_anexo fifo 6 2 100 200 500
```

Formato de salida: indice de la anotacion, hebra (L = lectora, E = escritora), accion (Pide/Entra/Sale), turno (solo FIFO) y el estado reconstruido (lectoras/escritoras activas y pendientes). "<-- evidencia" marca el evento.

 
