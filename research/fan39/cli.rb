usage='sudo /usr/local/bin/sb1fan [status | full | auto | rpm N | off]'
abort usage if ARGV[0]=='--help'
abort usage unless Process.uid==0
cmd=ARGV[0]||'status'
keys={'full'=>'SB1FanFull','auto'=>'SB1FanAuto','rpm'=>'SB1FanRPM','off'=>'SB1FanStopTest'}
rpm=nil
if cmd=='rpm'
 abort usage unless ARGV.length==2 && ARGV[1]=~/\A\d{4}\z/
 rpm=ARGV[1].to_i
else
 abort usage unless ARGV.size<=1 && (cmd=='status'||keys.key?(cmd))
end
read=reader('SB1ECRead','SB1CheckMode','SB1TrialMode')
def sample(read)
 r=read.call
 abort 'EC readback failed' unless r.size==16 && r[0,4].unpack1('H*')=='00c9a216' && r.getbyte(15)<128
 r[4,10].unpack('CCn4')
end
mode,fan,target,actual,high,low=sample(read)
unless cmd=='status'
 abort 'Enable SB1 Factory Mode in OpenCore first.' unless mode==0
 abort "Allowed RPM #{low}..#{high}" if rpm && !rpm.between?([3500,low].max,[9000,high].min)
 puts 'Brief fan stop test, up to 3 seconds below 55 C, then automatic.' if cmd=='off'
 reader('SB1ECRead',keys.fetch(cmd),nil,rpm).call
 sleep 0.35
 mode,fan,target,actual,high,low=sample(read)
 abort "Unexpected mode #{fan}. Check status." unless {'full'=>[2],'rpm'=>[1],'auto'=>[0,3],'off'=>[0,3]}.fetch(cmd).include?(fan)
end
puts "EC=#{%w[MANUFACTURING CUSTOMER].fetch(mode)} fan=#{%w[PID MANUAL FULL OFF].fetch(fan)} RPM=#{actual} target=#{fan<2 ? target : '-'} PID_limits=#{low}..#{high}"
