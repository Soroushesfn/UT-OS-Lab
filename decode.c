#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h"

#define SHIFT 4  // Sum of our numbers mod 26
#define ARR_LEN 500
#define LEN 26

// For concatenating each part of thr string together
void mystrcat(char *dest, const char *src) {
  while (*dest) {
    dest++;  
  }
  while (*src) {
    *dest++ = *src++; 
  }
  *dest = '\0';  
}

void decode(char* input, char* output) {
  int i;
  for(i = 0; input[i] != '\0'; i++) {
    char c = input[i];

    if(c >= 'A' && c <= 'Z') {
      output[i] = ((c - 'A' - SHIFT + 26) % 26) + 'A';
    }
    else if(c >= 'a' && c <= 'z') {
      output[i] = ((c - 'a' - SHIFT + 26) % 26) + 'a';
    }
    else {
      output[i] = c;
    }
  }
  output[i] = '\0'; // Null-terminate the string
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    printf(2, "Error\n");
    exit();
  }

  char input[ARR_LEN];
  char output[ARR_LEN];
  input[0] = '\0';  
  for (int i = 1; i < argc; i++) {
    mystrcat(input, argv[i]); 
    if (i < argc - 1) {
      mystrcat(input, " "); 
    }
  }
  decode(input, output);

  // Write the decoded output to "result.txt"
  int new_file = open("result.txt", O_CREATE | O_RDWR);
  if (new_file < 0) {
    printf(2, "Error: could not open result.txt\n");
    exit();
  }
  write(new_file, output, strlen(output));
  close(new_file);
  exit();
}
