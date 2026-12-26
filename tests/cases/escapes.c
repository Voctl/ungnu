/*
 * "unterminated-looking quote in a comment
 * asprintf(x, "y");
 */
// line comment with trailing backslash continues \
   asprintf(x, "continued comment");
const char *a = "quote \" and backslash \\";
const char *b = "line splice \
asprintf(x, 1)";
char c = '\'';
char d = '"';
char e = '\\';
const char *multi = "first part"
	" asprintf(x, 1)";
#define STR(x) #x

int main(void)
{
	return (int)(a[0] + b[0] + c + d + e + multi[0]);
}
