int n;
int sum;
int i;

read(n);
sum = 0;
i = 1;

while (i <= n) {
    sum = sum + i;
    i = i + 1;
}

if (sum > 100) {
    write(sum);
} else {
    write(0 - sum);
}
