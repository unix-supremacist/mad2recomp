package main
import ("bytes";"compress/zlib";"encoding/binary";"os";"mad2launcher/iga")
// addent SRC.bld OUT.bld NAME FILE REF.bld : copies an archive and adds one entry; the entry's name hash is taken from REF, which already has it
func pack(d []byte) []byte { var b bytes.Buffer
 for len(d)>0 { n:=min(len(d),iga.ChunkDecompressedSize); var z bytes.Buffer; w,_:=zlib.NewWriterLevel(&z,9); w.Write(d[:n]); w.Close()
  binary.Write(&b,binary.BigEndian,uint16(z.Len())); b.Write(z.Bytes()); for b.Len()%int(iga.ChunkAlignment)!=0 {b.WriteByte(0)}; d=d[n:] }
 return b.Bytes() }
func main(){ a,e:=iga.Open(os.Args[1]); if e!=nil{panic(e)}
 var es []iga.RepackEntry; var mode,maxo,crc uint32
 for i,f:=range a.Entries{ x:=iga.RepackEntry{Name:f.Name,CRC:f.CRC,Offset:f.Descriptor.DataOffset,DecompressedSize:f.Descriptor.DecompressedSize,Mode:f.Descriptor.Mode}
  if f.Name=="ENGLISH.pak"{mode=f.Descriptor.Mode}; if f.Name==os.Args[3]{panic("already there")}
  var b bytes.Buffer; if e:=a.ExtractRawData(i,&b);e!=nil{panic(e)}; x.Data=b.Bytes()
  if f.IsCompressed(){ x.ChunkOffsets,x.ChunkZlib,x.TotalSectors,e=a.ChunkRows(i); if e!=nil{panic(e)} }
  if x.Offset>maxo{maxo=x.Offset}; es=append(es,x) }
 r,e:=iga.Open(os.Args[5]); if e!=nil{panic(e)}; for _,f:=range r.Entries{ if f.Name==os.Args[3]{crc=f.CRC} }; if crc==0{panic("no hash")}
 d,e:=os.ReadFile(os.Args[4]); if e!=nil{panic(e)}
 es=append(es,iga.RepackEntry{Name:os.Args[3],CRC:crc,Offset:maxo+1,DecompressedSize:uint32(len(d)),Mode:mode,Data:pack(d)})
 if e:=iga.Repack(os.Args[2],es,iga.RepackOptions{Version:a.Header.Version,MemoryPoolIndex:a.Header.MemoryPoolIndex,OriginalReserved:a.Header.Reserved,KeepZlib:true});e!=nil{panic(e)} }
