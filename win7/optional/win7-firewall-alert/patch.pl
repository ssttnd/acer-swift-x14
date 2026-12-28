# perl patch.pl <FirewallControlPanel.dll 6.1.7779> <patched copy>
# "Allow access" asks for administrator rights. If the prompt is refused, this build uses the object it did not get and crashes.
# The patch checks the answer and takes the function's own error exit, as after any other failure.
use strict; my ($in, $out) = @ARGV; open my $f, '<:raw', $in or die $!; local $/; my $d = <$f>; close $f;
my $pe = unpack 'V', substr $d, 60, 4; my $n = unpack 'v', substr $d, $pe + 6, 2; my $o = $pe + 24 + unpack 'v', substr $d, $pe + 20, 2;
my @s = map { [unpack 'V4', substr $d, $o + 40 * $_ + 8, 16] } 0 .. $n - 1; my ($t) = grep { $_->[1] <= 0x1890a && 0x1890a < $_->[1] + $_->[0] } @s;
my $off = sub { $_[0] - $t->[1] + $t->[3] }; my $at = 0x1890a; my $exit = 0x18926 + 585 - 6; my ($js) = unpack 'l<', substr $d, $off->(0x18920) + 2, 4; $exit = 0x18926 + $js;
die "another build\n" unless substr($d, $off->($at), 7) eq "\x48\x8b\x4d\xd7\x48\x8b\x01" && substr($d, $off->(0x18920), 2) eq "\x0f\x88";
my $end = $t->[1] + $t->[0]; my $cave = ($end + 15) & ~15; my $len = 32; die "no room\n" if $cave - $t->[1] + $len > $t->[2] || substr($d, $off->($cave), $len) =~ /[^\0]/;
my $c = "\x44\x8b\xe8" . "\x85\xc0"; my $to = sub { pack 'l<', $_[0] - ($cave + length($c) + $_[1]) };
$c .= "\x0f\x88" . $to->($exit, 6); $c .= "\x48\x8b\x4d\xd7\x48\x85\xc9"; $c .= "\x0f\x84" . $to->($exit, 6); $c .= "\x48\x8b\x01"; $c .= "\xe9" . $to->($at + 7, 5);
substr($d, $off->($cave), length $c) = $c; substr($d, $off->($at), 7) = "\xe9" . pack('l<', $cave - $at - 5) . "\x66\x90";
substr($d, $o + 40 * (grep { $s[$_] == $t } 0 .. $n - 1)[0] + 8, 4) = pack 'V', $cave + length($c) - $t->[1]; substr($d, $pe + 24 + 64, 4) = "\0" x 4;
open $f, '>:raw', $out or die $!; print $f $d; close $f; printf "exit %x, check at %x\n", $exit, $cave;
