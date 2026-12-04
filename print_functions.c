#include "main.h"

/**
 * print_char - prints a character
 * @args: list of arguments
 *
 * Return: number of characters printed
 */
int print_char(va_list args)
{
	char c = (char)va_arg(args, int);

	return (_putchar(c));
}

/**
 * print_string - prints a string
 * @args: list of arguments
 *
 * Return: number of characters printed
 */
int print_string(va_list args)
{
	char *s = va_arg(args, char *);
	int count = 0;

	if (s == NULL)
		s = "(null)";
	while (s[count] != '\0')
	{
		_putchar(s[count]);
		count++;
	}
	return (count);
}

/**
 * print_number - prints an unsigned number recursively
 * @n: the number to print
 *
 * Return: number of characters printed
 */
static int print_number(unsigned int n)
{
	int count = 0;

	if (n / 10)
		count += print_number(n / 10);
	_putchar((n % 10) + '0');
	return (count + 1);
}

/**
 * print_int - prints a signed integer
 * @args: list of arguments
 *
 * Return: number of characters printed
 */
int print_int(va_list args)
{
	int n = va_arg(args, int);
	unsigned int num;
	int count = 0;

	if (n < 0)
	{
		_putchar('-');
		count++;
		num = -(unsigned int)n;
	}
	else
		num = n;
	return (count + print_number(num));
}
