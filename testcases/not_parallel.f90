program not_parallel_loop
  implicit none
  integer :: i
  integer, parameter :: n = 10
  real :: a(n), b(n)

  do i = 2, n
    a(i) = a(i-1) + b(i)
  end do

  print *, "Sequential dependency loop completed"
end program not_parallel_loop
