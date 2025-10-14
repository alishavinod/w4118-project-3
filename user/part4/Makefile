CC := gcc
CFLAGS := -Wall -Werror -g
LDFLAGS :=

OBJECTS := test.o

all: test seven_states


test: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS)

seven_states: seven_states.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ seven_states.o

clean:
	rm -f test seven_states *.o

.PHONY: clean
