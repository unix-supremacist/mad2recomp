package main

func lockFile(string) (func(), error) { return func() {}, nil }

func systemNeeds() (short, command string) { return "", "" }
