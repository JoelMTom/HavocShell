.PHONY: all

CC := clang
CFLAGS := -std=c17 -g -O0

TARGET := msh
SRC := msh.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

rebuild: clean all

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(TARGET)
