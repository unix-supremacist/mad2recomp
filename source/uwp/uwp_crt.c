/* UWP test app: MinGW's runtime pseudo-relocator is pulled in by crt2.o and
 * calls VirtualProtect/VirtualQuery from KERNEL32, which are not in the UWP
 * API list.  Our image only needs the PE base relocations the loader does, so
 * this no-op satisfies the CRT reference and keeps those two imports out. */
void _pei386_runtime_relocator(void) { }
