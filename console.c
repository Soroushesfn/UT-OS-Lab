// Console input and output.
// Input is from the keyboard or serial port.
// Output is written to the screen and serial port.

#include "types.h"
#include "defs.h"
#include "param.h"
#include "traps.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "x86.h"

// define arrow
#define UP_ARROW 0xE2
#define DN_ARROW 0xE3
#define LFARROW 0xE4
#define RTARROW 0xE5
#define FORWARD 1
#define BACKWARD 0
#define ARROW_UP 1
#define ARROW_DOWN 0
#define NUMCOL 80
#define NUMROW 25
#define INPUT_BUF 128

// define minus character for displaying negative values
#define MINUS 45
#define DOT 46

struct INP_STRUCT{
  char buf[INPUT_BUF];
  uint r;  // Read index
  uint w;  // Write index
  uint e;  // Edit index
} input, copy_input;

struct INP_STRUCT history[11];
int hist_size; // Number of commands stored in history (from 0 to 10 including the current input)
int hist_current; // Current index in the history
int hist_most_res; // Index where the most recent command is stored
struct INP_STRUCT temp_input; // For holding "history" command when typed


// static voids
static void consputc(int);

// static variables
static int panicked = 0;
static int cap = 0;
static int copy_mode = 0; // Flag to indicate if we are in copy mode
static int cap_copy = 0;

static struct {
  struct spinlock lock;
  int locking;
} cons;


static void
printint(int xx, int base, int sign)
{
  static char digits[] = "0123456789abcdef";
  char buf[16];
  int i;
  uint x;

  if(sign && (sign = xx < 0))
    x = -xx;
  else
    x = xx;

  i = 0;
  do{
    buf[i++] = digits[x % base];
  }while((x /= base) != 0);

  if(sign)
    buf[i++] = '-';

  while(--i >= 0)
    consputc(buf[i]);
}
//PAGEBREAK: 50

// Print to the console. only understands %d, %x, %p, %s.
void
cprintf(char *fmt, ...)
{
  int i, c, locking;
  uint *argp;
  char *s;

  locking = cons.locking;
  if(locking)
    acquire(&cons.lock);

  if (fmt == 0)
    panic("null fmt");

  argp = (uint*)(void*)(&fmt + 1);
  for(i = 0; (c = fmt[i] & 0xff) != 0; i++){
    if(c != '%'){
      consputc(c);
      continue;
    }
    c = fmt[++i] & 0xff;
    if(c == 0)
      break;
    switch(c){
    case 'd':
      printint(*argp++, 10, 1);
      break;
    case 'x':
    case 'p':
      printint(*argp++, 16, 0);
      break;
    case 's':
      if((s = (char*)*argp++) == 0)
        s = "(null)";
      for(; *s; s++)
        consputc(*s);
      break;
    case '%':
      consputc('%');
      break;
    default:
      // Print unknown % sequence to draw attention.
      consputc('%');
      consputc(c);
      break;
    }
  }

  if(locking)
    release(&cons.lock);
}

void
panic(char *s)
{
  int i;
  uint pcs[10];

  cli();
  cons.locking = 0;
  // use lapiccpunum so that we can call panic from mycpu()
  cprintf("lapicid %d: panic: ", lapicid());
  cprintf(s);
  cprintf("\n");
  getcallerpcs(&s, pcs);
  for(i=0; i<10; i++)
    cprintf(" %p", pcs[i]);
  panicked = 1; // freeze other CPU
  for(;;)
    ;
}

//PAGEBREAK: 50
#define BACKSPACE 0x100
#define CRTPORT 0x3d4
static ushort *crt = (ushort*)P2V(0xb8000);  // CGA memory

// shift forward crt
void shift_forward_crt(int pos)
{
  for (int i = pos + cap; i > pos; i--)
    crt[i] = crt[i - 1];
}

// shift backward crt
void shift_back_crt(int pos)
{
  for (int i = pos - 1; i < pos + cap; i++)
    crt[i] = crt[i+1];
}

int get_pos() {
  int pos;

  outb(CRTPORT, 14);
  pos = inb(CRTPORT + 1) << 8;
  outb(CRTPORT, 15);
  pos |= inb(CRTPORT + 1);

  return pos;
}

static void change_pos(int pos) {
  outb(CRTPORT, 14);
  outb(CRTPORT + 1, pos >> 8);
  outb(CRTPORT, 15);
  outb(CRTPORT + 1, pos);
}

static void
move_cursor(int move)
{
  int pos = get_pos();

  // int first_write_index = NUMCOL * ((int) pos / NUMCOL) + 2;

  // int last_index_line = ((((int) pos / NUMCOL) + 1) * NUMCOL - 1);
  
  if (move  && (cap > 0))
  {
    pos++;
    cap--;
  }
  else if((!move) && ((input.e - cap) > input.w)) // For not going further than the beginning of the line
  {
    if(crt[pos - 2] != (('$' & 0xff) | 0x0700)){ // Not going toward the dollar sign
      pos--;
    }
    cap++;
  }

  change_pos(pos);
}

static void shift_buffer_left(char *buf, int shift_val)
{
  for (int i = input.e - cap - 1; i < input.e; i++)
  {
    buf[(i) % INPUT_BUF] = buf[(i + shift_val) % INPUT_BUF]; // Shift elements to left
  }
  input.buf[input.e] = ' ';
}

static void shift_buffer_right(char *buf)
{
  for (int i = input.e; i > input.e - cap; i--)
  {
    buf[(i) % INPUT_BUF] = buf[(i-1) % INPUT_BUF]; // Shift elements to right
  }
}

// shift elements in copy_input to left
static void shift_buffer_left_copy(char *buf)
{
  for (int i = copy_input.e - cap_copy - 1; i < copy_input.e; i++)
  {
    buf[(i) % INPUT_BUF] = buf[(i + 1) % INPUT_BUF];
  }
  copy_input.buf[copy_input.e] = ' ';
}

// shift elements in copy_input to right
static void shift_buffer_right_copy(char *buf)
{
  for (int i = copy_input.e; i > copy_input.e - cap_copy; i--)
  {
    buf[(i) % INPUT_BUF] = buf[(i-1) % INPUT_BUF];
  }
}

static void print_copy_input() {
  for (int i = copy_input.w; i < copy_input.e; i++)
    consputc(copy_input.buf[i]);
}

// Clear the line
static void clear_line(){
  for (int i = 0; i < cap+128; i++){
    move_cursor(FORWARD);
  }
  cap = 0;
  int last = input.e; // End of line
  while ((last != input.w) && (input.buf[(last - 1) % INPUT_BUF] != '\n'))
  {
    last--;
    consputc(BACKSPACE);
  }
}

static void arrow_disp(int direction)
{

  // Arrow up action
  if (direction == ARROW_UP){
    if (hist_current == hist_most_res) // Store the current command that we are entering
    {
      history[hist_most_res % 11] = input;
    }
    clear_line();
    hist_current--; // Go to the previous command
    input = history[hist_current % 11];

    // Deleting '\n' from the end of the command and replacing it with null terminator
    input.e--;
    input.buf[input.e] = '\0';

    // Showing the command on the screen
    for (int i = (input.w); i < input.e; i++)
    {
    consputc(input.buf[i]);
    }
  }

  // Arrow down action
  else {
    if (hist_current < hist_most_res){ // Check for reaching the end of the history or not
      clear_line();
      hist_current++; // Go to the next command
      input = history[hist_current % 11];
      if ((hist_current != hist_most_res) && (input.e != input.w)){
        input.e--;
        input.buf[input.e] = '\0';
      }
      for (int i = (input.w); i < input.e; i++)
      {
        consputc(input.buf[i]);
      } 
    }
  }
}

// functions for part4

int is_digit(char c)
{
  if (c >= '0' && c <= '9')
    return 1;
  return 0;
}

char is_operator(char c)
{
    char operators[6] = {'+', '-', '=', '*', '/', '%'};
    for (int i = 0; i < 6; i++) {
        if (c == operators[i])
            return operators[i];
    }
    return 0;
}

int check_for_pattern(int *consputc_flag, int cap) {
  char s[5];
  for (int i = 5; i > 0; i--) {
    s[5 - i] = input.buf[input.e - cap - i];
  }
  if (is_digit(s[0]) && is_operator(s[1]) && is_digit(s[2]) && s[3] == '=' && s[4] == '?') {
    *consputc_flag = 0;
    return 1;    
  }
  return 0;
}

float apply_operation(int num1, char operator, int num2)
{
    switch (operator)
    {
    case '+': return num1 + num2; break;
    case '-': return num1 - num2; break;
    case '*': return num1 * num2; break;
    case '/': return (float) num1 / (float) num2; break;
    case '%': return num1 % num2; break;
    default: return 0.0;
    }
} 

float calculate_result(int cap)
{
  char s[5];
  for (int i = 5; i > 0; i--)
    s[5 - i] = input.buf[input.e - cap - i];
  float result = apply_operation(s[0] - '0', s[1], s[2] - '0');
  return result;
}

int is_integral(float result)
{
  float integral = (int) result;
  float decimal = result - integral;
  if (decimal == 0.0)
    return 1;
  else
    return 0;
}

void print_arithmetic_form(float result)
{
  for (int i = 0; i < 4; i++) consputc(BACKSPACE);  
  // check if it has decimal
  if (is_integral(result)) { 
    if (result >= 10)
    {
      int tens = (int) result / 10;
      int ones = (int) result % 10;
      consputc(tens + '0');
      consputc(ones + '0');
    }
    else if (result < 0)
    {
      char positive = (result * -1) + '0';
      consputc((char) MINUS);
      consputc(positive);
    }
    else
      consputc(result + '0');
  }
  else // fractional number
  {
    int integral = (int) result;
    float decimal = result - integral;
    int decimal_one_digit = (int) (decimal * 10);
    consputc(integral + '0');
    consputc((char) DOT);
    consputc(decimal_one_digit + '0');
  }
}

void modify_buffer_with_result(float result)
{
  for (int i = 0; i < 5; i++)
  {
    shift_buffer_left(input.buf, 1);
    input.e -= 1;
  }
  if (is_integral(result)) {
    if (result >= 10)
    {
      char tens = (result / 10) + '0';
      char ones = ((int) result % 10) + '0';
      shift_buffer_right(input.buf);
      input.buf[(input.e++ - cap) % INPUT_BUF] = tens;
      shift_buffer_right(input.buf);
      input.buf[(input.e++ - cap) % INPUT_BUF] = ones;
    }
    else if (result < 0)
    {
      char positive = (result * -1) + '0';
      shift_buffer_right(input.buf);
      input.buf[(input.e++ - cap) % INPUT_BUF] = (char) MINUS;
      shift_buffer_right(input.buf);
      input.buf[(input.e++ - cap) % INPUT_BUF] = positive;
    }
    else
    {
      shift_buffer_right(input.buf);
      input.buf[(input.e++ - cap) % INPUT_BUF] = result + '0';
    }
  }
  else // fractional number
  {
    int integral = (int) result;
    float decimal = result - integral;
    int decimal_one_digit = (int) (decimal * 10);
    shift_buffer_right(input.buf);
    input.buf[(input.e++ - cap) % INPUT_BUF] = integral + '0';
    shift_buffer_right(input.buf);
    input.buf[(input.e++ - cap) % INPUT_BUF] = (char) DOT;
    shift_buffer_right(input.buf);
    input.buf[(input.e++ - cap) % INPUT_BUF] = decimal_one_digit + '0';
  }

  // change the copy_input buffer
  if (copy_mode) {
    for (int i = 0; i < 5; i++)
    {
      shift_buffer_left_copy(copy_input.buf);
      copy_input.e -= 1;
    }
    if (is_integral(result)) {
      if (result >= 10)
      {
        char tens = (result / 10) + '0';
        char ones = ((int) result % 10) + '0';
        shift_buffer_right(copy_input.buf);
        copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = tens;
        shift_buffer_right(copy_input.buf);
        copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = ones;
      }
      else if (result < 0)
      {
        char positive = (result * -1) + '0';
        shift_buffer_right(copy_input.buf);
        copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = (char) MINUS;
        shift_buffer_right(copy_input.buf);
        copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = positive;
      }
      else
      {
        shift_buffer_right(copy_input.buf);
        copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = result + '0';
      }
    }
    else // fractional number
    {
      int integral = (int) result;
      float decimal = result - integral;
      int decimal_one_digit = (int) (decimal * 10);
      shift_buffer_right(copy_input.buf);
      copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = integral + '0';
      shift_buffer_right(copy_input.buf);
      copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = (char) DOT;
      shift_buffer_right(copy_input.buf);
      copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = decimal_one_digit + '0';
    }
  }
}
// end of functions for part4

static void
cgaputc(int c)
{
  int pos = get_pos();

  if(c == '\n')
    pos += 80 - pos%80;
  else if(c == BACKSPACE) {
    shift_back_crt(pos);
    if(pos > 0)
      --pos;
  } 
  else
  {
    shift_forward_crt(pos);
    crt[pos] = (c&0xff) | 0x0700;  // black on white
    pos++;
  }

  if(pos < 0 || pos > 25 * 80)
    panic("pos under/overflow");

  if((pos / 80) >= 24) {  // Scroll up.
    memmove(crt, crt+80, sizeof(crt[0])*23*80);
    pos -= 80;
    memset(crt+pos, 0, sizeof(crt[0])*(24*80 - pos));
  }

  change_pos(pos);

  crt[pos + cap] = ' ' | 0x0700; // space ra bezare tahe khat
}

void
consputc(int c)
{
  if(panicked) {
    cli();
    for(;;)
      ;
  }

  if(c == BACKSPACE) {
    uartputc('\b'); 
    uartputc(' '); 
    uartputc('\b');
  } 
  else
    uartputc(c);
  
  cgaputc(c);
}

#define C(x)  ((x)-'@')  // Control-x
#define KEY_UP          0xE2
#define KEY_DN          0xE3

void
consoleintr(int (*getc)(void))
{
  int c, doprocdump = 0;

  acquire(&cons.lock);
  while((c = getc()) >= 0){
    switch(c){
    case C('P'):  // Process listing.
      // procdump() locks cons.lock indirectly; invoke later
      doprocdump = 1;
      break;
    case C('U'):  // Kill line.
      while(input.e != input.w &&
            input.buf[(input.e-1) % INPUT_BUF] != '\n'){
        input.e--;
        consputc(BACKSPACE);
      }
      break;
    case C('H'): 
      case '\x7f':  // Backspace
        if(input.e != input.w && (input.e - input.w > cap)) {
          if (cap > 0)
            shift_buffer_left(input.buf, 1); // Shift the buffer to the left based on the capacity (cap)
          input.e--;
          consputc(BACKSPACE);
        }
        if(copy_input.e != copy_input.w && (copy_input.e - copy_input.w > cap_copy) && (copy_mode=1)) {
          if (cap_copy > 0) {
            shift_buffer_left_copy(copy_input.buf); // Shift the buffer to the left based on the capacity (cap)
          }
          copy_input.e--;
        }
      break;

    // left arrow
    case LFARROW:

        move_cursor(BACKWARD);
        if ((copy_input.e - cap_copy) > copy_input.w && copy_mode == 1)
          cap_copy++;
      break;
    
    // Right Arrow
    case RTARROW:
        move_cursor(FORWARD);
        if (cap_copy > 0 && copy_mode == 1)
          cap_copy--;
    break;

    // Up Arrow
    case KEY_UP:
      if((hist_most_res - hist_current < hist_size) && (hist_size != 0)) // Check for being empty or reaching the end of the history
        arrow_disp(ARROW_UP);
    break;

    // Down Arrow
    case KEY_DN:
      if((hist_most_res - hist_current > 0) && (hist_size != 0)) // Check for being empty or reaching the current command that we are entering
        arrow_disp(ARROW_DOWN);
    break;

    // Copy and Paste
    case C('S'):  // Start copying
      copy_input.e = copy_input.w;
      cap_copy = 0;
      copy_mode = 1;
      break;

    case C('F'):  // Ctrl+F to paste copied text
      if (copy_mode == 1) {
        copy_mode = 0;
      }
      print_copy_input();
      for (int i = copy_input.w; i < copy_input.e; i++)
        input.buf[(input.e++-cap)%INPUT_BUF] = copy_input.buf[i];
      break;

    default:
      if(c != 0 && input.e-input.r < INPUT_BUF){
        history[hist_current % 11] = input;
        c = (c == '\r') ? '\n' : c;
        if(c == '\n') {
          // consputc(input.buf[cap]);
          cap = 0;
          int is_history = 1;
          if((input.e - input.w) >= 7){
              char *hist_commandd = "history";
              for(int i=input.w, j=0; i< input.e; i++, j++) {
                if(j <= 6 && input.buf[i] != hist_commandd[j])
                  is_history = 0;
                else if((j>=7) && (input.buf[i] != ' ')) // Accepting history command with spaces after it
                  is_history = 0;
              }
              temp_input = input;
              if(is_history == 1){
                if (hist_size != 0)
                  consputc('\n');
                // Priniting history
                for(int i = 0; i < hist_size; i++){
                  input = history[(hist_most_res - i + 10) % 11];
                  input.e--;
                  input.buf[input.e] = '\0';
                  for (int i = (input.w); i < input.e; i++)
                  {
                    consputc(input.buf[i]);
                  } 
                  if (i != hist_size - 1)
                    consputc('\n');
              }
              input = temp_input; // Recover "history" and save it to history commands
            }
          }
        }

        shift_buffer_right(input.buf); // When something typed in the middle, the buffer should be shifted accoardingly
        shift_buffer_right_copy(copy_input.buf); // When something typed, the copy buffer should be shifted accoardingly
        input.buf[(input.e++ - cap) % INPUT_BUF] = c;
        // flag for consputc (if there's a ?, then the flag might be changed
        // so the ? is not appeared)

        if (copy_mode==1) {
          copy_input.buf[(copy_input.e++ - cap_copy) % INPUT_BUF] = c;
        }
        // consputc(c);
        int consput_flag = 1;

        // check for arithmetic pattern
        int has_pattern = 0;
        if (c == '?') {
          has_pattern = check_for_pattern(&consput_flag, cap);
          if (has_pattern)
          {
            float result = calculate_result(cap);
            print_arithmetic_form(result);
            modify_buffer_with_result(result);
          }
        }

        // conditional consput
        if (consput_flag)  
          consputc(c);
        
        if(c == '\n' || c == C('D') || input.e == input.r+INPUT_BUF){
          int idx_hist = hist_most_res % 11;
          // Adding the command to the history
          history[idx_hist] = input;
          hist_most_res++;
          hist_current = hist_most_res;
          if (hist_size < 10)
            hist_size++;
          input.w = input.e;
          wakeup(&input.r);
        }
      }
      break;
    }
  }
  release(&cons.lock);
  if(doprocdump) {
    procdump();  // now call procdump() wo. cons.lock held
  }
}

int
consoleread(struct inode *ip, char *dst, int n)
{
  uint target;
  int c;

  iunlock(ip);
  target = n;
  acquire(&cons.lock);
  while(n > 0){
    while(input.r == input.w){
      if(myproc()->killed){
        release(&cons.lock);
        ilock(ip);
        return -1;
      }
      sleep(&input.r, &cons.lock);
    }
    c = input.buf[input.r++ % INPUT_BUF];
    if(c == C('D')){  // EOF
      if(n < target){
        // Save ^D for next time, to make sure
        // caller gets a 0-byte result.
        input.r--;
      }
      break;
    }
    *dst++ = c;
    --n;
    if(c == '\n')
      break;
  }
  release(&cons.lock);
  ilock(ip);

  return target - n;
}

int
consolewrite(struct inode *ip, char *buf, int n)
{
  int i;

  iunlock(ip);
  acquire(&cons.lock);
  for(i = 0; i < n; i++)
    consputc(buf[i] & 0xff);
  release(&cons.lock);
  ilock(ip);

  return n;
}

void
consoleinit(void)
{
  initlock(&cons.lock, "console");

  devsw[CONSOLE].write = consolewrite;
  devsw[CONSOLE].read = consoleread;
  cons.locking = 1;

  ioapicenable(IRQ_KBD, 0);
}

// sina new code
void
printspaces(int count)
{
  for(int i = 0; i < count; ++i)
    cprintf(" ");
}

int count_digits(int n) {
  int count = 0;
  while(n!= 0) {
    n/=10;
    ++count;
  }
  return count;
}
// end of sina new code