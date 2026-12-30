#include <stdio.h>
#include <string.h>

/* Password stored XOR-ed with a rolling key, so it never shows up in the strings. */
static const unsigned char secret[] = { 0x22, 0x6D, 0x68, 0x39, 0x3C, 0x38, 0x32, 0x24, 0x43, 0x42 };

__declspec(noinline) int check_password(const char* input)
{
    size_t length = strlen(input);
    size_t i;
    if(length != sizeof(secret))
        return 0;
    for(i = 0; i < length; i++)
    {
        unsigned char expected = (unsigned char)(secret[i] ^ (0x5A + i));
        if((unsigned char)input[i] != expected)
            return 0;
    }
    return 1;
}

int main(int argc, char* argv[])
{
    if(argc != 2)
    {
        puts("usage: crackme <password>");
        return 1;
    }
    if(check_password(argv[1]))
        puts("Access granted. Well done!");
    else
        puts("Wrong password.");
    return 0;
}
