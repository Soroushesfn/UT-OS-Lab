#include "types.h"
#include "stat.h"
#include "user.h"
#include "fcntl.h"

#define NUM_OF_SHIFT 17  // Sum of our numbers mod 26
#define ARR_LEN 500
#define NUM_OF_LETTERS 26


// For concatenating each part of the string together
void new_strcat(char *dest, const char *src) {
  while (*dest) {
    dest++; 
  }
  while (*src) {
    *dest++ = *src++;  
  }
  *dest = '\0';  
}

// Function to encode using Caesar Cipher
void encode(char* inp_buf, char* out_buf) {
  int i;
  for(i = 0; inp_buf[i] != '\0'; i++) {
    char c = inp_buf[i];

    // Shifting based on the character
    if(c >= 'A' && c <= 'Z') {
      out_buf[i] = ((c - 'A' + NUM_OF_SHIFT) % NUM_OF_LETTERS) + 'A';
    }
    else if(c >= 'a' && c <= 'z') {
      out_buf[i] = ((c - 'a' + NUM_OF_SHIFT) % NUM_OF_LETTERS) + 'a';
    }
    else {
      out_buf[i] = c;
    }
  }
  out_buf[i] = '\0'; // Putting null at the end of the string
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    printf(2, "Too few arguments for encode command\n");
    exit();
  }

  char inp_buf[ARR_LEN];
  char out_buf[ARR_LEN];

  // Empty Input 
  inp_buf[0] = '\0';
  // Obtain inp_buf
  for (int i = 1; i < argc; i++) {
    // Concatenate evety parts of the string that is seperated by space
    new_strcat(inp_buf, argv[i]); 
    if (i < argc - 1) {
      new_strcat(inp_buf, " ");  // Add a space between words
    }
    if (i == argc - 1) {
      new_strcat(inp_buf, "\n");
    }
  }

  encode(inp_buf, out_buf);
  // Write the encoded out_buf to "result.txt"
  int new_file = open("result.txt", O_CREATE | O_RDWR);
  if (new_file < 0) {
    printf(2, "Error occured while opennig result.txt\n");
    exit();
  }
  write(new_file, out_buf, strlen(out_buf));
  close(new_file);
  exit();
}
