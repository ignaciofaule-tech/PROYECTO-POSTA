
.equ MUESTRAS, 10 #muestras de las cuales se realizará promedio
.equ TIEMPO, 100 #tiempo entre muestras (en ms)
.equ UMBRAL, 3500#Umbral de gas
.data
lista_muestras: .space 40 #Lista donde se guardan las muestras (.space 4*MUESTRAS) 
.text
.global detector

detector:
call adc_ini #Inicio el coversor analógico digital

addi s0,a0,0 #Lo guardo en s0

la s7, lista_muestras #s7 guarda un puntero a la lista de muestras

li s1, MUESTRAS #s1 guarda la cantidad de muestras en las que se hará el promedio
li s2, TIEMPO #s2 guarda el tiempo entre muestras
li s4, UMBRAL #s4 guarda el umbral

addi s5,x0, 0 #s5 guarda la suma de las lecturas, se inicializa en 0
addi s3,x0, 0 #s3 será un contador, inicializo en 0
addi s6, x0, 0 #s6 es 0 solo si la alarma está desactivada
addi s8, x0, 0 #s8 guarda el promedio

addi t0, x0, 0

inicializar_lista: #Inicializa la lista de muestras en 0.
slli t1,t0,2 #Se multiplcia el contador t0 por 4 (tamaño de int)
add t1,s7,t1 #t1 guarda la poisición t0 de la lista s7
sw x0, 0(t1) #ingreso 0 en la posición
addi t0,t0,1 #Sumo 1 al contador t0
blt t0,s1, inicializar_lista #Me mantengo en el bucle hasta llenar la lista
loop:
addi a0,s0,0 #Cargo el conversor ADC en a0 (argumento de la funcion)
call adc_lectura
add s5, a0, s5 #Se suma la lectura a s5

slli t0,s3, 2 #Se multiplica por 4 al contador s3 (por el tamaño del int)
add t0, s7, t0 #Ahora t0 está en la posición s3 de la lista s7 (corresponde a la muestra mas antigua)
lw t1, 0(t0) #Guardo en t1 la muestra mas antigua

sub s5, s5,t1 #Se le resta la muestra mas antigua a la suma s5

sw a0, 0(t0) #Se sobreescribe la muestra mas antigua con la nueva

addi a0, s2, 0 #Cargo el tiempo de espera en a0 (argumento de la funcion)
call espera #Espero "s2" milisegundos

addi s3,s3,1 #Sumo 1 al contador s3
blt s3, s1, indice_correcto #Si el indice es posible (no pasa de MUESTRAS-1) paso directamente a la división
addi s3,x0,0 #Si el indice no es posible, se corrige para que sea circular (indice MUESTRAS pasa a ser indice 0)
indice_correcto:
div s8, s5, s1 #Divido para obtener el promedio (suma / cantidad)
addi a0, s8,0 #Guardo el promedio en a0
call escribe_promedio
addi a0, s8,0
bne s6,x0, desactivar_alarma #Si la alarma está activada, voy a ver si necesito desactivarla
#Si Alarma desactivada entonces
blt a0,s4, loop #Si el promedio es menor al umbral, sigo sensando
addi s6,x0,1 #Si no, activo la alarma
call send_alarma
j loop

desactivar_alarma:
#Si alarma activada entonces
bgt a0,s4, loop #Si el promedio sigue pasando el umbral, sigo sensando
addi s6,x0,0 #Si no, desactivo la alarma
call send_desalarma 

j loop

