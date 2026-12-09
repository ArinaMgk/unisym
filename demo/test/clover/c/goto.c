// ASCII C99 TAB4 LF
// Docutitle: Clover C Frontend Goto Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

static int labeled_return(int condition, int left, int right) {
	if (condition) first: second: return condition ? left : right;
	else goto last;
last:
	return condition ? left : right;
}

int main() {
	if (labeled_return(1, 3, 7) != 3 || labeled_return(0, 3, 7) != 7)
		return 200;
	int value = 0;

	goto initialize;
dead:
	value = 100;

initialize: {
	value = 4;
}

repeat:
	value += 2;
	if (value < 10) goto repeat;
	goto finish;

unused: ;
	value = 99;

finish:
	return value;
}
