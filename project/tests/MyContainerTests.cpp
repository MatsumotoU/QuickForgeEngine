// 利用側の公開 PCH だけでコンテナを使えることも検証する

/// @brief 重複した要素だけが先頭に移動し 残りの順序が維持されることを確認する
int MyContainerTests() {
	QFE::MoveToTopStack<int> stack;
	stack.Push(1);
	stack.Push(2);
	stack.Push(3);
	stack.Push(2);
	if (stack.Size() != 3) return 1;
	if (stack.Pop() != 2 || stack.Pop() != 3 || stack.Pop() != 1) return 2;
	if (stack.Size() != 0) return 3;
	stack.Push(1);
	stack.Clear();
	return stack.Size() == 0 ? 0 : 4;
}
