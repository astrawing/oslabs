
libs:
	gcc -fPIC -shared impl1.c -o lib/libimpl1.so -lm
	gcc -fPIC -shared impl2.c -o lib/libimpl2.so -lm

prog1:
	gcc prog1.c -Llib -limpl1 -Wl,-rpath,'$$ORIGIN/../lib' -o bin/prog1_first
	gcc prog1.c -Llib -limpl2 -Wl,-rpath,'$$ORIGIN/../lib' -o bin/prog1_second

prog2:
	gcc prog2.c -ldl -o ./bin/prog2

.PHONY: all prog1 prog2