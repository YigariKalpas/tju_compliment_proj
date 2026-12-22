int n;
read(n);
int sum = 0;
while (n > 0) {
    sum = sum + n;
    n = n - 1;
}
if (n != 0 && 10 / n > 1)
    write(0);
else
    write(sum);
write(n == 0 || 10 / n > 1);
