#include <stdio.h>

int main(void)
{
    int count = 3;
    char letter = 'A';
    char message[] = "Hello, lexer!";

    count += 2;
    if (count >= 5 && count != 10)
    {
        printf("%s %c\n", message, letter);
    }

    return 0;
}
