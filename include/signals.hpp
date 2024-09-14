#pragma once

// Sets what `signal_number` does: SIG_DFL, SIG_IGN or a function. Reports the
// error and returns false if that fails.
bool set_signal(int signal_number, void (*handler)(int));
