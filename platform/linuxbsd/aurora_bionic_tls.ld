/* Keeps bionic TLS slots reserved at the start of the executable TLS block. */
SECTIONS
{
  .tdata : { KEEP(*(.tdata.bionic_slots)) *(.tdata .tdata.* .gnu.linkonce.td.*) }
}
INSERT BEFORE .tbss;
