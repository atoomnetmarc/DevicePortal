// Time server for the firmware: answers each DNS question with one address and gives the time of the browser.

const PORT = { dns: 53, ntp: 123 };
const SERVER_IP = [192, 0, 2, 1]; // Documentation address, no real server
const SECONDS_1900_TO_1970 = 2208988800;

/** Answers an IPv4 address question. Gives an empty answer to other questions, such as IPv6. */
function dnsAnswer(query) {
  let end = 12;
  while (query[end]) end += query[end] + 1;
  end += 5; // End of the name, type and class
  const isAddress = query[end - 3] === 1;
  const header = [query[0], query[1], 0x81, 0x80, 0, 1, 0, isAddress ? 1 : 0, 0, 0, 0, 0];
  const record = [0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, ...SERVER_IP];
  return new Uint8Array([...header, ...query.subarray(12, end), ...(isAddress ? record : [])]);
}

function ntpAnswer(query) {
  const answer = new Uint8Array(48);
  answer.set([0x24, 1]); // Version 4, server, stratum 1
  answer.set(query.subarray(40, 48), 24); // The firmware checks its own time stamp
  const view = new DataView(answer.buffer);
  const now = Date.now() / 1000 + SECONDS_1900_TO_1970;
  for (const at of [32, 40]) {
    view.setUint32(at, now);
    view.setUint32(at + 4, (now % 1) * 2 ** 32);
  }
  return answer;
}

/**
 * Answers a UDP event of the emulator when it is a question for the time server.
 * @param {object} emulator
 * @param {Uint8Array} body the body of the event: port of the firmware, server address, server port, data
 */
export function answerTimeRequest(emulator, body) {
  const view = new DataView(body.buffer, body.byteOffset, body.byteLength);
  const serverPort = view.getUint16(6, true);
  const answer = { [PORT.dns]: dnsAnswer, [PORT.ntp]: ntpAnswer }[serverPort];
  if (answer) emulator.net_udp_send(view.getUint16(0, true), body.subarray(2, 6), serverPort, answer(body.subarray(8)));
}
